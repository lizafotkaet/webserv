#include "includes.h"
#include "Cgi/Cgi.h"
#include "http/HttpResponseBuilder.hpp"

#include <cstdlib>
#include <filesystem>
#include <sys/wait.h>

static void closeFd(int& fd)
{
	if (fd != -1)
		close(fd);
	fd = -1;
}

// ---------- construction ----------

Cgi::Cgi(const RouteResult& route, const HttpRequest& request, const ServerConfig& server)
	: m_Server(server), m_Pid(-1), m_StdinFd(-1), m_StdoutFd(-1),
	  m_StartTime(std::time(nullptr)), m_Body(request.Body), m_BodySent(0)
{
	start(route, request);

	// Nothing to send: close right away so the script sees EOF instead of waiting forever
	if (m_Body.empty())
		closeStdin();
}

Cgi::~Cgi()
{
	closeStdin();
	closeStdout();
	if (m_Pid > 0)
	{
		// If it already exited this kill does nothing. Either way waitpid can't hang after SIGKILL,
		// and it makes sure we don't leave a zombie.
		kill(m_Pid, SIGKILL);
		waitpid(m_Pid, nullptr, 0);
	}
}

void Cgi::start(const RouteResult& route, const HttpRequest& request)
{
	// Prepare everything BEFORE fork(), so the child only has to make a few system calls
	const std::filesystem::path script(route.fsPath);
	std::string dir = script.parent_path().string();
	if (dir.empty())
		dir = ".";
	std::string file = script.filename().string();   // just the name, because we chdir() to its folder
	std::string interpreter = route.cgiInterpreter;

	std::vector<std::string> env = buildEnv(route, request, m_Server);
	std::vector<char*> envp;
	for (std::string& s : env)
		envp.push_back(s.data());
	envp.push_back(nullptr);
	char* argv[] = { interpreter.data(), file.data(), nullptr };

	int in[2] = {-1, -1};    // server writes in[1]  -> script reads in[0]
	int out[2] = {-1, -1};   // script writes out[1] -> server reads out[0]
	try {
		if (pipe(in) == -1 || pipe(out) == -1)
			throw std::runtime_error("pipe() failed");

		// Only OUR ends are non-blocking, the script expects normal blocking stdin/stdout
		setNonBlocking(in[1]);
		setNonBlocking(out[0]);

		m_Pid = fork();
		if (m_Pid == -1)
			throw std::runtime_error("fork() failed");
	} catch (...) {
		// The destructor doesn't run when the constructor throws, so clean up here
		for (int* fd : { &in[0], &in[1], &out[0], &out[1] })
			closeFd(*fd);
		throw;
	}

	if (m_Pid == 0)
	{
		// ----- child: becomes the script, must never return from here -----
		if (dup2(in[0], STDIN_FILENO) != -1 && dup2(out[1], STDOUT_FILENO) != -1
			&& chdir(dir.c_str()) == 0)
		{
			close(in[0]);
			close(in[1]);
			close(out[0]);
			close(out[1]);
			std::signal(SIGPIPE, SIG_DFL);   // the server ignores it, and execve would keep that
			execve(argv[0], argv, envp.data());
		}
		// Not std::exit(): that would run the server's cleanup code in the child.
		// The parent sees empty output -> 502
		std::_Exit(1);
	}

	// ----- parent: the script's ends are not ours. Keeping out[1] open = we'd never get EOF -----
	close(in[0]);
	close(out[1]);
	m_StdinFd = in[1];
	m_StdoutFd = out[0];
}

// ---------- environment ----------

std::vector<std::string> Cgi::buildEnv(const RouteResult& route, const HttpRequest& request,
                                       const ServerConfig& server)
{
	std::vector<std::string> env = {
		"GATEWAY_INTERFACE=CGI/1.1",
		"SERVER_SOFTWARE=webserv",
		"SERVER_PROTOCOL=HTTP/1.0",
		"REDIRECT_STATUS=200",   // php-cgi refuses to run without it
		"PATH=/usr/local/bin:/usr/bin:/bin",
		"REQUEST_METHOD=" + methodToString(request.Method),
		"QUERY_STRING=" + request.Query,
		"SCRIPT_NAME=" + route.uriPath,
		"PATH_INFO=" + route.uriPath,
		"SCRIPT_FILENAME=" + std::filesystem::absolute(route.fsPath).lexically_normal().string(),
		// Not the client's header: a chunked request has none, and the body is already un-chunked
		"CONTENT_LENGTH=" + std::to_string(request.Body.size()),
	};

	if (!server.Listens.empty())
		env.push_back("SERVER_PORT=" + std::to_string(server.Listens.front().Port));
	if (!server.ServerNames.empty())
		env.push_back("SERVER_NAME=" + server.ServerNames.front());
	else if (!server.Listens.empty())
		env.push_back("SERVER_NAME=" + server.Listens.front().Host);

	// Every other request header becomes HTTP_<NAME>: "user-agent" -> HTTP_USER_AGENT
	for (const auto& [name, value] : request.Headers)
	{
		if (name == "content-type")
		{
			env.push_back("CONTENT_TYPE=" + value);
			continue;
		}
		// "proxy" would become HTTP_PROXY, which many programs trust as a setting ("httpoxy" attack)
		if (name == "content-length" || name == "transfer-encoding" || name == "proxy")
			continue;
		std::string key = "HTTP_";
		for (char c : name)
		{
			if (c == '-')
				c = '_';
			else if (c >= 'a' && c <= 'z')
				c -= 'a' - 'A';
			key += c;
		}
		env.push_back(key + "=" + value);
	}
	return env;
}

// ---------- getters ----------

int Cgi::getStdinFd() const{
	return m_StdinFd;
}

int Cgi::getStdoutFd() const{
	return m_StdoutFd;
}

time_t Cgi::getStartTime() const{
	return m_StartTime;
}

// ---------- pipe I/O ----------

bool Cgi::writeBody()
{
	ssize_t n = write(m_StdinFd, m_Body.data() + m_BodySent, m_Body.size() - m_BodySent);

	// The script closed its stdin without reading everything. That's allowed: it may still answer.
	if (n <= 0)
		return false;

	m_BodySent += n;
	return m_BodySent < m_Body.size();
}

bool Cgi::readOutput()
{
	char buf[8192];
	ssize_t n = read(m_StdoutFd, buf, sizeof(buf));

	// 0 = EOF, the script is done writing. -1 = error, work with what we have
	if (n <= 0)
		return false;

	m_Output.append(buf, n);
	return true;
}

void Cgi::closeStdin(){
	closeFd(m_StdinFd);
}

void Cgi::closeStdout(){
	closeFd(m_StdoutFd);
}

// ---------- script output -> HTTP response ----------

// "Status: 404 Not Found" -> 404, or -1 if it's garbage
static int parseStatus(const std::string& value)
{
	if (value.size() < 3 || (value.size() > 3 && value[3] != ' '))
		return -1;
	int code = 0;
	for (int i = 0; i < 3; ++i)
	{
		if (value[i] < '0' || value[i] > '9')
			return -1;
		code = code * 10 + (value[i] - '0');
	}
	return (code >= 200 && code <= 599) ? code : -1;
}

// The output looks like a response without the status line:
//   Content-Type: text/html\n
//   Status: 404 Not Found\n      (optional, 200 if missing)
//   \n
//   body...
HttpResponse Cgi::buildResponse() const
{
	const HttpResponse badGateway = HttpResponseBuilder::BuildError(HttpStatusCode::BAD_GATEWAY, m_Server);
	HttpResponse res;
	int status = -1;
	size_t pos = 0;

	while (true)
	{
		size_t end = m_Output.find('\n', pos);
		if (end == std::string::npos)
			return badGateway;   // no empty line, so the headers never ended

		std::string line = m_Output.substr(pos, end - pos);
		pos = end + 1;
		if (line.ends_with('\r'))   // scripts may use \n or \r\n
			line.pop_back();
		if (line.empty())
			break;   // end of headers, the body starts at pos

		size_t colon = line.find(':');
		if (colon == std::string::npos || colon == 0)
			return badGateway;

		std::string name = line.substr(0, colon);
		for (char& c : name)
			if (c >= 'A' && c <= 'Z')
				c += 'a' - 'A';   // Serialize() expects lowercase names
		size_t start = line.find_first_not_of(" \t", colon + 1);
		std::string value = (start == std::string::npos) ? "" : line.substr(start);

		if (name == "status")
		{
			status = parseStatus(value);
			if (status == -1)
				return badGateway;
		}
		else if (name != "transfer-encoding")   // we always send a plain body with content-length
			res.Headers[name] = value;
	}

	const bool hasLocation = res.Headers.contains("location");
	if (!res.Headers.contains("content-type") && !hasLocation && status == -1)
		return badGateway;   // a script must send at least one of these

	if (status == -1)
		status = hasLocation ? 302 : 200;
	res.StatusCode = static_cast<HttpStatusCode>(status);
	res.Body = m_Output.substr(pos);
	return res;
}

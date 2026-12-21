#include "includes.hpp"
#include "cgi/Cgi.hpp"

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

Cgi::Cgi(const RouteResult& route, HttpRequest& request, const ServerConfig& server, std::uint16_t localPort)
	: m_Server(server), m_Pid(-1), m_StdinFd(-1), m_StdoutFd(-1),
	  m_LastActivity(std::time(nullptr)), m_BodySent(0)
{
	start(route, request, localPort);
	m_Body = std::move(request.Body);
	//HERE NOTE DELETE PLS
		// Scripts usually answer with about as much as they got, so allocate that up front instead of growing step by step
	//m_Output.reserve(m_Body.size());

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

void Cgi::start(const RouteResult& route, const HttpRequest& request, std::uint16_t localPort)
{
	// Prepare everything BEFORE fork(), so the child only has to make a few system calls
	const std::filesystem::path script(route.fsPath);
	std::string dir = script.parent_path().string();
	if (dir.empty())
		dir = ".";
	std::string file = script.filename().string();   // just the name, because we chdir() to its folder
	std::string interpreter = route.cgiInterpreter;

	// A relative path like "./cgi_tester" means relative to where webserv was started,
	// but the child chdir()s to the script's folder first, so resolve it now
	if (interpreter.find('/') != std::string::npos){
		interpreter = std::filesystem::absolute(interpreter).lexically_normal().string();
	} 

	std::vector<std::string> env = buildEnv(route, request, m_Server, localPort);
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
                                       const ServerConfig& server, std::uint16_t localPort)
{
	std::vector<std::string> env = {
		"GATEWAY_INTERFACE=CGI/1.1",
		"REDIRECT_STATUS=200",   // we need this for other cgi's
		"SERVER_PROTOCOL=HTTP/" + request.HttpVersion,
		"PATH=/usr/local/bin:/usr/bin:/bin",
		"REQUEST_METHOD=" + methodToString(request.Method),
		"QUERY_STRING=" + request.Query,
		"SCRIPT_NAME=" + route.uriPath,
		"PATH_INFO=" + route.uriPath,
		"REQUEST_URI=" + request.Path + (request.Query.empty() ? "" : "?" + request.Query),
		"SCRIPT_FILENAME=" + std::filesystem::absolute(route.fsPath).lexically_normal().string(),
		// Not the client's header: a chunked request has none, and the body is already un-chunked
		"CONTENT_LENGTH=" + std::to_string(request.Body.size()),
	};

	// The listen entry this request actually came in on (a block can listen on several ports)
	const ListenAddress* listen = nullptr;
	for (const ListenAddress& addr : server.Listens)
		if (addr.Port == localPort)
		{
			listen = &addr;
			break;
		}
	if (!listen && !server.Listens.empty())
		listen = &server.Listens.front();

	if (localPort != 0)
		env.push_back("SERVER_PORT=" + std::to_string(localPort));
	else if (listen)
		env.push_back("SERVER_PORT=" + std::to_string(listen->Port));
	auto host = request.Headers.find("host");
	if (host != request.Headers.end() && !host->second.empty())
		env.push_back("SERVER_NAME=" + host->second.substr(0, host->second.rfind(':')));
	else if (listen)
		env.push_back("SERVER_NAME=" + listen->Host);

	// Every other request header becomes HTTP_<NAME>: "user-agent" -> HTTP_USER_AGENT
	for (const auto& [name, value] : request.Headers)
	{
		if (name == "content-type")
		{
			env.push_back("CONTENT_TYPE=" + value);
			continue;
		}
		if (name == "content-length" || name == "transfer-encoding")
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

time_t Cgi::getLastActivity() const{
	return m_LastActivity;
}

std::string& Cgi::getOutput(){
	return m_Output;
}

// ---------- pipe I/O ----------

bool Cgi::writeBody()
{
	ssize_t n = write(m_StdinFd, m_Body.data() + m_BodySent, m_Body.size() - m_BodySent);

	// The script closed its stdin without reading everything. That's allowed: it may still answer.
	if (n <= 0)
		return false;

	m_BodySent += n;
	m_LastActivity = std::time(nullptr);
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
	m_LastActivity = std::time(nullptr);
	return true;
}

void Cgi::closeStdin(){
	closeFd(m_StdinFd);
	std::string().swap(m_Body);
}

void Cgi::closeStdout(){
	closeFd(m_StdoutFd);
}

CgiResponseType Cgi::GetCgiResponseType(bool hasLoc, bool hasCT, int status)
{
	bool hasStatus = status != -1;
	if (hasLoc && hasCT)
		return CgiResponseType::CLIENT_REDIRECT_WITH_DOCUMENT;

	if (hasLoc && hasStatus)
	{
		if (status >= 300 && status < 400)
			return CgiResponseType::CLIENT_REDIRECT;
		return CgiResponseType::INVALID;
	}

	if (hasLoc)
		return CgiResponseType::LOCAL_REDIRECT;

	if (hasCT)
		return CgiResponseType::DOCUMENT;

	return CgiResponseType::INVALID;
}
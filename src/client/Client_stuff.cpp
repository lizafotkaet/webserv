#include "includes.h"
#include "http/HttpResponseBuilder.hpp"

Client::Client(int fd, const std::vector<const ServerConfig*>& configs)
	: m_Fd(fd), m_Configs(configs), m_State(READING),
	  m_LastActivity(std::time(nullptr)), m_InternalRedirects(0), m_BytesSent(0)
{
}

int Client::getFd() const{ 
	return m_Fd; 
}

Client::State Client::getState() const{ 
	return m_State; 
}

time_t Client::getLastActivity() const{ 
	return m_LastActivity; 
}	

// No virtual hosts: the first server block for this address is the default one
const ServerConfig& Client::getConfig() const{ 
	return *m_Configs.front(); 
}

bool Client::onReadable(){
	char buf[8192]{};
	ssize_t n = recv(m_Fd, buf, sizeof(buf), 0);

	// 0 = client closed the connection, -1 = error.
	// The subject forbids checking errno here, so both mean "drop this client".
	if (n <= 0)
		return false;

	m_LastActivity = std::time(nullptr);
	m_ReadBuffer.append(buf, n);

	// Give the parser exactly the n bytes we got (buf has no '\0' at the end)
	m_Parser.AppendBytes(std::string_view(buf, n));

	if (m_Parser.resultState == HttpParserResultState::VALID) {
		// std::cout << m_Parser.result.Method << ' ';
		// std::cout << m_Parser.result.Path << ' ';
		// std::cout << m_Parser.result.Query << '\n';
		handleRequest();
	}
	else if (m_Parser.resultState == HttpParserResultState::INVALID) {
		auto code = m_Parser.parsingStatusCode;
		if (code == HttpStatusCode::UNKNOWN) code = HttpStatusCode::BAD_REQUEST;
		setResponse(HttpResponseBuilder::BuildError(code, getConfig()).Serialize(false));
	}
	// UNFINISHED: do nothing, wait for the next recv()

	return true;
}

bool Client::onWritable()
{
	ssize_t n = send(m_Fd, m_WriteBuffer.data() + m_BytesSent,
	                 m_WriteBuffer.size() - m_BytesSent, MSG_NOSIGNAL);
	if (n <= 0)
		return false;

	m_LastActivity = std::time(nullptr);
	m_BytesSent += n;
	if (m_BytesSent == m_WriteBuffer.size())
		m_State = DONE;   // HTTP/1.0: close after the response
	return true;
}

void Client::setResponse(const std::string& response)
{
	m_WriteBuffer = response;
	m_BytesSent = 0;
	m_State = WRITING;
	m_LastActivity = std::time(nullptr);
}

void Client::onTimeout()
{
	// Reset the clock so the 408 gets its own full window to be sent
	// m_LastActivity = std::time(nullptr);
	setResponse(HttpResponseBuilder::BuildError(HttpStatusCode::REQUEST_TIMEOUT, getConfig()).Serialize(false));
}

void Client::abortCgi(HttpStatusCode code)
{
	m_Cgi.reset();   // kills the script, reaps it and closes the pipes
	// Reset the clock so the error gets its own full window to be sent
	// m_LastActivity = std::time(nullptr);
	const bool headOnly{m_Parser.result.Method == HttpMethod::HEAD};
	setResponse(HttpResponseBuilder::BuildError(code, getConfig()).Serialize(headOnly));
}

// The parser gave us a complete request: ask the router what to do, then do it.
void Client::handleRequest()
{
	runRequest(m_Parser.result);
}

void Client::runRequest(const HttpRequest& request)
{
	const RouteResult route{Router::route(request, getConfig())};
	const bool headOnly{m_Parser.result.Method == HttpMethod::HEAD};
	if (route.action == RouteAction::Cgi)
	{
		try {
			m_Cgi.emplace(route, request, getConfig());
			m_State = CGI_RUNNING;   // no response yet, the Server watches the pipes now
		} catch (const std::exception&) {
			setResponse(HttpResponseBuilder::BuildError(HttpStatusCode::INTERNAL_SERVER_ERROR, getConfig()).Serialize(headOnly));
		}
		return;
	}
	setResponse(HttpResponseBuilder::Build(route, request).Serialize(headOnly));
}

std::optional<Cgi>& Client::getCgi() {
	return m_Cgi;
}

//MIKA I NEED TO UNCOMMENT THE CGI BUILDER IN UR RESPONSE BUILDER OTHERWISE THIS BITCH WON'T COMPILE
// (see below)

void Client::finishCgi()
{
	if (!m_Cgi)
		return;
	// Reset the clock: the script may have run for longer than CLIENT_TIMEOUT
	// m_LastActivity = std::time(nullptr);
	const bool headOnly{m_Parser.result.Method == HttpMethod::HEAD};
	std::variant<HttpResponse, CgiLocalRedirect> result{HttpResponseBuilder::BuildCgi(m_Cgi->getOutput(), getConfig())};
	m_Cgi.reset();   // closes the pipes and reaps the child

	if (const HttpResponse* response = std::get_if<HttpResponse>(&result))
	{
		setResponse(response->Serialize(headOnly));
		return;
	}

	if (++m_InternalRedirects > MAX_INTERNAL_REDIRECTS)
	{
		setResponse(HttpResponseBuilder::BuildError(HttpStatusCode::INTERNAL_SERVER_ERROR, getConfig()).Serialize(headOnly));
		return;
	}

	const CgiLocalRedirect& target{std::get<CgiLocalRedirect>(result)};
	HttpRequest request;
	request.Method = HttpMethod::GET;
	request.Path = target.Path;
	request.Query = target.Query;
	request.RequestUri = target.Query.empty() ? target.Path : target.Path + "?" + target.Query;
	request.HttpVersion = m_Parser.result.HttpVersion;
	request.Headers = m_Parser.result.Headers;
	for (const char* name : { "content-length", "content-type", "transfer-encoding" })
		request.Headers.erase(name);
	runRequest(request);
}


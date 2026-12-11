#include "includes.h"

Client::Client(int fd, const std::vector<const ServerConfig*>& configs)
	: m_Fd(fd), m_Configs(configs), m_State(READING),
	  m_LastActivity(std::time(nullptr)), m_BytesSent(0)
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
		std::cout << m_Parser.result.Path << ' ';
		std::cout << m_Parser.result.Query << '\n';
		handleRequest();
	}
	else if (m_Parser.resultState == HttpParserResultState::INVALID) {
		// Temporary error response until real error pages exist
		int code = static_cast<int>(m_Parser.parsingStatusCode);
		if (code == 0)
			code = 400;
		std::string body = "Error " + std::to_string(code) + "\n";
		setResponse(
			"HTTP/1.0 " + std::to_string(code) + " Error\r\n"
			"Content-Type: text/plain\r\n"
			"Content-Length: " + std::to_string(body.size()) + "\r\n"
			"\r\n" + body);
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
}

// The parser gave us a complete request: ask the router what to do, then do it.
void Client::handleRequest()
{
	const RouteResult route = Router::route(m_Parser.result, getConfig());

	switch (route.action) {
		case RouteAction::Redirect: {
			std::string body = "Moved to " + route.redirectTarget + "\n";
			setResponse(
				"HTTP/1.0 " + std::to_string(route.statusCode) + " Redirect\r\n"
				"Location: " + route.redirectTarget + "\r\n"
				"Content-Type: text/plain\r\n"
				"Content-Length: " + std::to_string(body.size()) + "\r\n"
				"\r\n" + body);
			return;
		}
		case RouteAction::Error: {
			// TODO: use route.server->ErrorPages[route.statusCode] if it exists
			std::string body = "Error " + std::to_string(route.statusCode) + "\n";
			std::string allow = route.allowHeader.empty() ? "" : "Allow: " + route.allowHeader + "\r\n";
			setResponse(
				"HTTP/1.0 " + std::to_string(route.statusCode) + " Error\r\n"
				+ allow +
				"Content-Type: text/plain\r\n"
				"Content-Length: " + std::to_string(body.size()) + "\r\n"
				"\r\n" + body);
			return;
		}
		// TODO: replace each of these with the real handler (GET file, autoindex, upload, delete, CGI)
		case RouteAction::StaticFile:
		case RouteAction::Autoindex:
		case RouteAction::Upload:
		case RouteAction::Delete:
		case RouteAction::Cgi:
			break;
	}

	// Temporary: show what the router decided
	static const char* names[] = { "StaticFile", "Autoindex", "Redirect", "Upload", "Delete", "Cgi", "Error" };
	std::string body =
		std::string("action:   ") + names[static_cast<int>(route.action)] + "\n"
		"uri:      " + route.uriPath + "\n"
		"location: " + (route.location ? route.location->Path : "(none)") + "\n"
		"fsPath:   " + route.fsPath + "\n";
	setResponse(
		"HTTP/1.0 200 OK\r\n"
		"Content-Type: text/plain\r\n"
		"Content-Length: " + std::to_string(body.size()) + "\r\n"
		"\r\n" + body);
}

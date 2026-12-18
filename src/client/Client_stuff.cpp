#include "includes.h"
#include "http/HttpResponseBuilder.hpp"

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
}

void Client::onTimeout()
{
	// Reset the clock so the 408 gets its own full window to be sent
	m_LastActivity = std::time(nullptr);
	setResponse(HttpResponseBuilder::BuildError(HttpStatusCode::REQUEST_TIMEOUT, getConfig()).Serialize(false));
}

// The parser gave us a complete request: ask the router what to do, then do it.
void Client::handleRequest()
{
	const RouteResult route{Router::route(m_Parser.result, getConfig())};
	const bool headOnly{m_Parser.result.Method == HttpMethod::HEAD};
	setResponse(HttpResponseBuilder::Build(route, m_Parser.result).Serialize(headOnly));
}

#include "includes.hpp"
#include "http/HttpResponseBuilder.hpp"

Client::Client(int fd, const std::vector<const ServerConfig*>& configs)
	: m_Fd(fd), m_LocalPort(0), m_Configs(configs), m_State(READING),
	  m_LastActivity(std::time(nullptr)), m_InternalRedirects(0), m_BytesSent(0)
{
	// A server block can listen on several ports: ask the socket which one this client used
	sockaddr_in local{};
	socklen_t len = sizeof(local);
	if (getsockname(fd, reinterpret_cast<sockaddr*>(&local), &len) == 0 && local.sin_family == AF_INET)
		m_LocalPort = ntohs(local.sin_port);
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

	// Give the parser exactly the n bytes we got (buf has no '\0' at the end)
	m_Parser.AppendBytes(std::string_view(buf, n));

	if (m_Parser.resultState == HttpParserResultState::HEADERS_COMPLETE) {
		const auto limit = Router::getBodyLimit(m_Parser.result, getConfig());
		if (!limit) {
			setResponse(HttpResponseBuilder::BuildError(HttpStatusCode::BAD_REQUEST, getConfig()), false);
			return true;
		}
		m_Parser.ResumeBody(*limit);
	}

	if (m_Parser.resultState == HttpParserResultState::VALID) {
		// std::cout << m_Parser.result.Method << ' ';
		// std::cout << m_Parser.result.Path << ' ';
		// std::cout << m_Parser.result.Query << '\n';
		handleRequest(m_Parser.result);
	}
	else if (m_Parser.resultState == HttpParserResultState::INVALID) {
		auto code = m_Parser.parsingStatusCode;
		if (code == HttpStatusCode::UNKNOWN) code = HttpStatusCode::BAD_REQUEST;
		setResponse(HttpResponseBuilder::BuildError(code, getConfig()), false);
	}
	// UNFINISHED: do nothing, wait for the next recv()

	return true;
}

bool Client::onWritable()
{
	// Send the head first, then the body
	// if sent amount is lower than the size of headers, we're still sending headers
	const bool inHead = m_BytesSent < m_WriteHead.size();
	// choose which buffer to use
	const std::string& buffer = inHead ? m_WriteHead : m_WriteBody;
	// calc offset, get rid of head size if we're sending body (because they're 2 diff buffers)
	const size_t offset = inHead ? m_BytesSent : m_BytesSent - m_WriteHead.size();
	// and now send
	ssize_t n = send(m_Fd, buffer.data() + offset, buffer.size() - offset, MSG_NOSIGNAL);
	if (n <= 0)
		return false;

	m_LastActivity = std::time(nullptr);
	m_BytesSent += n;
	if (m_BytesSent == m_WriteHead.size() + m_WriteBody.size())
		m_State = DONE;   // HTTP/1.0: close after the response
	return true;
}

void Client::setResponse(HttpResponse response, bool headOnly)
{
	m_WriteHead = response.SerializeHead();
	if (response.SendsBody(headOnly))
		m_WriteBody = std::move(response.Body);
	else
		m_WriteBody.clear();
	m_BytesSent = 0;
	m_State = WRITING;
	m_LastActivity = std::time(nullptr);
}

void Client::onTimeout()
{
	// Reset the clock so the 408 gets its own full window to be sent
	// m_LastActivity = std::time(nullptr);
	setResponse(HttpResponseBuilder::BuildError(HttpStatusCode::REQUEST_TIMEOUT, getConfig()), false);
}


void Client::handleRequest(HttpRequest& request)
{
	// in route we set the flag to cgi
	const RouteResult route{Router::route(request, getConfig())};
	const bool headOnly{m_Parser.result.Method == HttpMethod::HEAD};
	if (route.action == RouteAction::Cgi)
	{
		try {
			// create a cgi object in client, set its state to CGI RUNNING so the event loop catches it
			m_Cgi.emplace(route, request, getConfig(), m_LocalPort);
			m_State = CGI_RUNNING;   // no response yet, the Server watches the pipes now
		} catch (const std::exception&) {
			setResponse(HttpResponseBuilder::BuildError(HttpStatusCode::INTERNAL_SERVER_ERROR, getConfig()), headOnly);
		}
		return;
	}
	setResponse(HttpResponseBuilder::Build(route, request), headOnly);
}



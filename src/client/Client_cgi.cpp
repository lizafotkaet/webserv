#include "includes.hpp"
#include "http/HttpResponseBuilder.hpp"

std::optional<Cgi>& Client::getCgi() {
	return m_Cgi;
}

void Client::finishCgi()
{
	if (!m_Cgi)
		return;
	// Reset the clock: the script may have run for longer than CLIENT_TIMEOUT
	// m_LastActivity = std::time(nullptr);
	const bool headOnly{m_Parser.result.Method == HttpMethod::HEAD};
	std::variant<HttpResponse, CgiLocalRedirect> result{HttpResponseBuilder::BuildCgi(std::move(m_Cgi->getOutput()), getConfig())};
	m_Cgi.reset();   // closes the pipes and reaps the child

	if (HttpResponse* response = std::get_if<HttpResponse>(&result))
	{
		setResponse(std::move(*response), headOnly);
		return;
	}

	if (++m_InternalRedirects > MAX_INTERNAL_REDIRECTS)
	{
		setResponse(HttpResponseBuilder::BuildError(HttpStatusCode::INTERNAL_SERVER_ERROR, getConfig()), headOnly);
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
	handleRequest(request);
}

void Client::abortCgi(HttpStatusCode code)
{
	m_Cgi.reset();   // kills the script, reaps it and closes the pipes
	// Reset the clock so the error gets its own full window to be sent
	const bool headOnly{m_Parser.result.Method == HttpMethod::HEAD};
	setResponse(HttpResponseBuilder::BuildError(code, getConfig()), headOnly);
}
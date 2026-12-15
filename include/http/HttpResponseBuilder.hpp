#pragma once
#include "http/HttpResponse.hpp"
#include "http/Router.h"

class HttpResponseBuilder {
	public:
	static HttpResponse Build(const RouteResult& rr, const HttpRequest& hr);
	static HttpResponse BuildError(HttpStatusCode sc, const ServerConfig& conf);
	private:
	static std::string_view mimeType(const std::string& path);
	static HttpResponse buildStaticFile(const RouteResult& rr);
};
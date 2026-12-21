#pragma once
#include "http/HttpResponse.hpp"
#include "http/Router.h"
#include <variant>

struct CgiLocalRedirect {
	std::string Path;
	std::string Query;
};

class HttpResponseBuilder {
	public:
	static HttpResponse Build(const RouteResult& rr, const HttpRequest& hr);
	static HttpResponse BuildError(HttpStatusCode sc, const ServerConfig& conf, bool noLookup = false);
	// MIKA pls have a look at this one
	// MIKA IM SORRY IT WON'T BUILD WITHOUT THIS BISH
	static std::variant<HttpResponse, CgiLocalRedirect> BuildCgi(const std::string& output, const ServerConfig& conf);
	private:
	static std::string_view mimeType(const std::string& path);
	static HttpResponse buildStaticFile(const RouteResult& rr);
	static HttpResponse buildRedirect(const RouteResult& rr);
	static HttpResponse buildAutoindex(const RouteResult& rr);
	static HttpResponse buildDelete(const RouteResult& rr);
	static HttpResponse buildUpload(const RouteResult& rr, const HttpRequest& hr);
	static std::string generateUploadName(const std::filesystem::path& directory, std::string_view extension = "");
	static std::string_view uploadExtension(std::string_view contentType, const ServerConfig& server);
};
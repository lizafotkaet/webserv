#pragma once
#include "http/HttpResponse.hpp"
#include "http/Router.h"

class HttpResponseBuilder {
	public:
	static HttpResponse Build(const RouteResult& rr, const HttpRequest& hr);
	static HttpResponse BuildError(HttpStatusCode sc, const ServerConfig& conf, bool noLookup = false);
	private:
	static std::string_view mimeType(const std::string& path);
	static HttpResponse buildStaticFile(const RouteResult& rr);
	static HttpResponse buildRedirect(const RouteResult& rr);
	static HttpResponse buildAutoindex(const RouteResult& rr);
	static HttpResponse buildDelete(const RouteResult& rr);
	static HttpResponse buildUpload(const RouteResult& rr, const HttpRequest& hr);
	static std::string generateUploadName(const std::filesystem::path& directory, std::string_view extension = "");
};
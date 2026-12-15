#include "http/HttpResponseBuilder.hpp"
#include "helpers/GeneralHelpers.hpp"

HttpResponse HttpResponseBuilder::Build(const RouteResult& rr, const HttpRequest& hr) {
	switch (rr.action) {
		case RouteAction::StaticFile: return buildStaticFile(rr); break;
	}
}

HttpResponse HttpResponseBuilder::BuildError(HttpStatusCode sc, const ServerConfig& conf) {
	//TODO: read ErrorPages first
	//TODO: questions about ErrorPages: are the paths full paths or do I need to do shit?
	int code = static_cast<int>(sc);
	std::string html = "<html><head><title>Error " + std::to_string(code) + "</title></head><body><h1>Error " 
	+ std::to_string(code) + " - " + std::string(GeneralHelpers::HttpStatusReason(sc))
	+ "</h1><p>Sorry!</p></body></html>";
	
	HttpResponse res;
	res.StatusCode = sc;
	res.Body = html;
	res.Headers.emplace("content-type", "text/html");
	return res;
}

#include <filesystem>
#include <string>
#include <string_view>
#include <unordered_map>

std::string_view HttpResponseBuilder::mimeType(const std::string& path)
{
	static const std::unordered_map<std::string_view, std::string_view> types = {
		{".html", "text/html"},
		{".htm", "text/html"},
		{".css", "text/css"},
		{".js", "text/javascript"},
		{".json", "application/json"},
		{".txt", "text/plain"},
		{".xml", "application/xml"},
		{".png", "image/png"},
		{".jpg", "image/jpeg"},
		{".jpeg", "image/jpeg"},
		{".gif", "image/gif"},
		{".svg", "image/svg+xml"},
		{".ico", "image/x-icon"},
		{".webp", "image/webp"},
		{".pdf", "application/pdf"},
		{".zip", "application/zip"},
		{".mp4", "video/mp4"},
		{".mp3", "audio/mpeg"},
		{".woff", "font/woff"},
		{".woff2", "font/woff2"},
	};

	std::string ext = std::filesystem::path(path).extension().string();
	for (char& c : ext)
		if (c >= 'A' && c <= 'Z')
			c += 'a' - 'A';

	auto it = types.find(ext);
	if (it == types.end())
		return "application/octet-stream";
	return it->second;
}

HttpResponse HttpResponseBuilder::buildStaticFile(const RouteResult& rr) {
	std::optional<std::string> fileContents = GeneralHelpers::ReadFile(rr.fsPath);
	if (!fileContents) return BuildError(HttpStatusCode::INTERNAL_SERVER_ERROR, *rr.server);
	HttpResponse res;
	res.Body = res.Body = std::move(*fileContents);
	res.StatusCode = HttpStatusCode::OK;
	auto [ptr, success] = res.Headers.try_emplace("content-type", mimeType(rr.fsPath));
	if (!success) return BuildError(HttpStatusCode::INTERNAL_SERVER_ERROR, *rr.server);
	return res;
}
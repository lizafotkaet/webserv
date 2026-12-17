#include <filesystem>
#include <string>
#include <string_view>
#include <unordered_map>
#include "http/HttpResponseBuilder.hpp"
#include "helpers/GeneralHelpers.hpp"

HttpResponse HttpResponseBuilder::Build(const RouteResult& rr, const HttpRequest& hr) {
	switch (rr.action) {
		case RouteAction::StaticFile: return buildStaticFile(rr);
		case RouteAction::Error: {
			HttpResponse errResponse = BuildError(static_cast<HttpStatusCode>(rr.statusCode), *rr.server);
			if (rr.statusCode == 405)
				errResponse.Headers.try_emplace("allow", rr.allowHeader);
			return errResponse;
		}
		case RouteAction::Redirect: return buildRedirect(rr);
		case RouteAction::Autoindex: return buildAutoindex(rr);
		case RouteAction::Delete: return buildDelete(rr);
		// case RouteAction::CGI return buildCGI(rr);
		default: return BuildError(HttpStatusCode::NOT_IMPLEMENTED, *rr.server);
	}
}

HttpResponse HttpResponseBuilder::BuildError(HttpStatusCode sc, const ServerConfig& conf, bool noLookup) {
	int code = static_cast<int>(sc);
	auto errorPagePath = conf.ErrorPages.find(code);
	HttpResponse res;
	res.StatusCode = sc;
	if (errorPagePath == conf.ErrorPages.end()
	|| errorPagePath->second.find_first_not_of('/') == std::string::npos
	|| noLookup) {
		std::string html = "<html><head><title>Error " + std::to_string(code) + "</title></head><body><h1>Error " 
		+ std::to_string(code) + " - " + std::string(GeneralHelpers::HttpStatusReason(sc))
		+ "</h1><p>Sorry!</p></body></html>";
		res.Body = html;
		res.Headers.emplace("content-type", "text/html");
	}
	else {
		std::string_view path = errorPagePath->second;
		if (path.starts_with("/")) path = path.substr(path.find_first_not_of('/'));
		std::filesystem::path fullPath = std::filesystem::path(conf.Root) / path;
		std::error_code ec;
		bool isFile = std::filesystem::is_regular_file(fullPath, ec);
		if (!isFile) return BuildError(sc, conf, true);
		std::optional<std::string> fileContents = GeneralHelpers::ReadFile(fullPath);
		if (!fileContents) return BuildError(sc, conf, true);
		res.Body = std::move(*fileContents);
		res.Headers.try_emplace("content-type", mimeType(fullPath));
	}
	return res;
}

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
	res.Body = std::move(*fileContents);
	res.StatusCode = HttpStatusCode::OK;
	res.Headers.try_emplace("content-type", mimeType(rr.fsPath));
	return res;
}

HttpResponse HttpResponseBuilder::buildRedirect(const RouteResult& rr) {
	HttpResponse res;
	res.StatusCode = static_cast<HttpStatusCode>(rr.statusCode);
	res.Headers.try_emplace("location", rr.redirectTarget);
	return res;
}

HttpResponse HttpResponseBuilder::buildAutoindex(const RouteResult& rr) {
	std::error_code ec;
	std::filesystem::directory_iterator iter(rr.fsPath, ec);
	if (ec) return BuildError(HttpStatusCode::INTERNAL_SERVER_ERROR, *rr.server);
	std::string escapedUriPath = GeneralHelpers::EscapeHtml(rr.uriPath);
	HttpResponse res;
	res.StatusCode = static_cast<HttpStatusCode>(rr.statusCode);
	res.Body = "<html><head><title>Index of "
						+ escapedUriPath + "</title></head><body><h1>Index of " + escapedUriPath
						+ "</h1><ul><li><a href=\"../\">../</a></li>";
	for (;
		!ec && iter != std::filesystem::directory_iterator();
		iter.increment(ec)) {
			const std::filesystem::directory_entry& entry = *iter;
			std::string name = entry.path().filename().string();
			std::string urlName = GeneralHelpers::UrlEncode(name);
			std::string htmlName = GeneralHelpers::EscapeHtml(name);
			std::error_code ec2;
			bool isDir = entry.is_directory(ec2);
			if (isDir) {
				urlName += "/";
				htmlName += "/";
			}
			if ((!isDir && !entry.is_regular_file(ec2)) || name.starts_with('.')) continue;
			res.Body += "<li><a href=\"" + urlName + "\">" + htmlName + "</a></li>";
	}
	res.Body += "</ul></body></html>";
	res.Headers.emplace("content-type", "text/html");
	return res;
}

HttpResponse HttpResponseBuilder::buildDelete(const RouteResult& rr) {
	std::error_code ec;
	bool removed = std::filesystem::remove(rr.fsPath, ec);
	if (ec) return BuildError(HttpStatusCode::INTERNAL_SERVER_ERROR, *rr.server);
	if (!removed) return BuildError(HttpStatusCode::NOT_FOUND, *rr.server);
	HttpResponse res;
	res.StatusCode = HttpStatusCode::NO_CONTENT;
	return res;
}
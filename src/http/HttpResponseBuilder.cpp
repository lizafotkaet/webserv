#include <filesystem>
#include <string>
#include <string_view>
#include <unordered_map>
#include "http/HttpResponseBuilder.hpp"
#include "http/HttpParser.hpp"
#include "helpers/GeneralHelpers.hpp"
#include "helpers/WSConvert.hpp"
#include "cgi/Cgi.hpp"
#include <iostream>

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
		// RouteAction::Cgi must not end up here: run the script first, then call BuildCgi() with its output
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

// MIKA THIS BUILD CGI METHOD IS AI GENERATED BUT I NEED IT TO UNDERSTAND WTF IS GOING ON (I'LL TRY AND COMPILE LATER MAYBE BUT IT'S SUPPOSED TO WITH THIS STUFF UNCOMMENTED SRORRYYYY)

// The output looks like a response without the status line:
//   Content-Type: text/html\n
//   Status: 404 Not Found\n      (optional, 200 if missing)
//   \n
//   body...
// Gives a 502 if the output makes no sense.
std::variant<HttpResponse, CgiLocalRedirect> HttpResponseBuilder::BuildCgi(const std::string& output, const ServerConfig& conf) {
	HttpResponse res;
	int status = -1;
	size_t pos = 0;
	std::cout << "Cgi output:\r\n" << output << std::endl;

	while (true) {
		size_t end = output.find('\n', pos);
		// no empty line, so the headers never ended
		if (end == std::string::npos) return BuildError(HttpStatusCode::BAD_GATEWAY, conf);

		std::string_view line(output.data() + pos, end - pos);
		pos = end + 1;
		if (line.ends_with('\r')) line.remove_suffix(1); // scripts may use \n or \r\n
		if (line.empty()) break; // end of headers, the body starts at pos

		size_t colon = line.find(':');
		if (colon == std::string::npos || colon == 0) return BuildError(HttpStatusCode::BAD_GATEWAY, conf);

		std::string name(line.substr(0, colon));
		for (char& c : name)
			if (c >= 'A' && c <= 'Z')
				c += 'a' - 'A'; // Serialize() expects lowercase names
		size_t start = line.find_first_not_of(" \t", colon + 1);
		std::string_view value = (start == std::string_view::npos) ? "" : line.substr(start);

		if (name == "status") {
			auto tryStatus = WSConvert::TryParseNum<std::size_t>(value);
			if (!tryStatus || tryStatus.value() < 200 || tryStatus.value() > 599)
				return BuildError(HttpStatusCode::BAD_GATEWAY, conf);
			status = tryStatus.value();
		}
		// we always send a plain body with content-length, and the serializer calcs length itself
		else if (name != "transfer-encoding")
		{
			auto [iter, inserted] = res.Headers.try_emplace(name, value);
			// Check if it inserted. If not, that header name already exists
			if (!inserted) {
				// If it's one of the few headers that can not be repeated, mark request as invalid
				if (HttpParser::IsUnrepeatableHeader(name)) {
					return BuildError(HttpStatusCode::BAD_GATEWAY, conf);
				}
				// If repeatable, just append the new value (comma-separated)
				iter->second.append(", ").append(value);
			}
		}
	}

	bool hasLocation = res.Headers.contains("location");
	bool hasContentType = res.Headers.contains("content-type");
	CgiResponseType crt = Cgi::GetCgiResponseType(hasLocation, hasContentType, status);
	if (crt == CgiResponseType::INVALID) return BuildError(HttpStatusCode::BAD_GATEWAY, conf);
	if (status == -1)
	{
		if (crt == CgiResponseType::DOCUMENT) status = 200;
		else if (crt == CgiResponseType::LOCAL_REDIRECT)
		{
			const std::string& location = res.Headers.at("location");
			if (location.starts_with('/') && !location.starts_with("//"))
			{
				std::size_t query = location.find('?');
				if (query == std::string::npos)
					return CgiLocalRedirect{ location, "" };
				return CgiLocalRedirect{ location.substr(0, query), location.substr(query + 1) };
			}
			status = 302;
		}
		else status = 302;
	}
	res.StatusCode = static_cast<HttpStatusCode>(status);
	res.Body = output.substr(pos);
	return res;
}

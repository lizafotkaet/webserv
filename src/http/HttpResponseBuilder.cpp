#include <filesystem>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>
#include "http/HttpResponseBuilder.hpp"
#include "helpers/GeneralHelpers.hpp"
#include "helpers/MultipartHelpers.hpp"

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
		case RouteAction::Upload: return buildUpload(rr, hr);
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

	std::string ext = GeneralHelpers::ToLower(std::filesystem::path(path).extension().string());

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

HttpResponse HttpResponseBuilder::buildUpload(const RouteResult& rr, const HttpRequest& hr) {
	// Get content type header, build some paths we'll need, etc
	auto contentTypeHeader = hr.Headers.find("content-type");
	std::string contentType = "";
	if (contentTypeHeader != hr.Headers.end()) contentType = contentTypeHeader->second;
	std::filesystem::path uploadStore = std::filesystem::path(rr.fsPath);
	std::string locationBase = rr.location->Path + (rr.location->Path.ends_with('/') ? "" : "/");
	std::vector<std::string> savedNames;

	// If not multipart, we treat it as raw binary data
	if (!GeneralHelpers::ToLower(contentType).starts_with("multipart/form-data")) {
		// Generate unique name
		std::string fileName = generateUploadName(uploadStore);
		// Try to write file to the upload store, return 500 response if it fails
		if (!GeneralHelpers::WriteFile((uploadStore / fileName).string(), hr.Body))
			return BuildError(HttpStatusCode::INTERNAL_SERVER_ERROR, *rr.server);
		// add filename to the list of saved files
		savedNames.push_back(fileName);
	}
	else {
		// Find first multipart boundary to validate we're actually dealing with multipart format here
		std::optional<std::string> boundary = MultipartHelpers::ExtractBoundary(contentType);
		// Return 400 response otherwise
		if (!boundary)
			return BuildError(HttpStatusCode::BAD_REQUEST, *rr.server);
		// parse all the files out of the multipart request
		std::optional<std::vector<MultipartFile>> files = MultipartHelpers::ParseFiles(hr.Body, *boundary);
		// return 400 response if there are no files or it failed otherwise
		if (!files || files->empty())
			return BuildError(HttpStatusCode::BAD_REQUEST, *rr.server);
		for (const MultipartFile& file : *files) {
			// sanitize file names before doing anything
			std::optional<std::string> safeName = MultipartHelpers::SanitizeFileName(file.FileName);
			std::string fileName;
			std::error_code ec;
			// if we failed to get a proper filename from sanitization we just generate our own smh
			if (!safeName)
				fileName = generateUploadName(uploadStore);
			// if safe name is fine but already exists or otherwise failed to check for existence
			// we also generate one, but with the original extension preserved
			// TODO: maybe handle extensions better in general, next commit tho, cba right now
			else if (std::filesystem::exists(uploadStore / *safeName, ec) || ec)
				fileName = generateUploadName(uploadStore, std::filesystem::path(*safeName).extension().string());
			// if all goes well, take name out of optional and use it
				else
				fileName = *safeName;
			// Try to write file to the upload store, return 500 response if it fails
			if (!GeneralHelpers::WriteFile((uploadStore / fileName).string(), file.Content))
				return BuildError(HttpStatusCode::INTERNAL_SERVER_ERROR, *rr.server);
			savedNames.push_back(fileName);
		}
	}
	// Respond with 201 created
	HttpResponse res;
	res.StatusCode = HttpStatusCode::CREATED;
	// Only add location header if we saved exactly 1 file, because location only supports 1
	if (savedNames.size() == 1)
		res.Headers["location"] = locationBase + GeneralHelpers::UrlEncode(savedNames.front());
	// We're fancy and want to show what has been uploaded, so we create a lil page
	res.Body = "<html><head><title>Upload complete</title></head><body><h1>Upload complete</h1><ul>";
	for (const std::string& name : savedNames)
		res.Body += "<li><a href=\"" + GeneralHelpers::EscapeHtml(locationBase + GeneralHelpers::UrlEncode(name))
			+ "\">" + GeneralHelpers::EscapeHtml(name) + "</a></li>";
	res.Body += "</ul></body></html>";
	// Set content-type header of course
	res.Headers["content-type"] = "text/html";
	return res;
}

// Generates a hopefully unique filename for uploads
// Will check if the file exists and re-try with a different name if not
std::string HttpResponseBuilder::generateUploadName(const std::filesystem::path& directory, std::string_view extension)
{
	static unsigned long counter = 0;
	std::string name = "upload-" + std::to_string(std::time(nullptr)) + "-"
		+ std::to_string(counter++) + std::string(extension);
	std::error_code ec;
	if (std::filesystem::exists(directory / name, ec))
		return generateUploadName(directory, extension);
	return name;
}


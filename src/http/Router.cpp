#include "http/Router.h"

#include <filesystem>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

// Prefix match on whole path segments: "/upload" matches "/upload" and "/upload/a.txt",
// but NOT "/uploads".
static bool locationMatches(const std::string& uri, const std::string& locPath)
{
	if (locPath == "/")
		return true;
	if (!uri.starts_with(locPath))
		return false;
	return uri.size() == locPath.size() || uri[locPath.size()] == '/';
}

static const LocationConfig* findLocation(const std::string& uri, const ServerConfig& server)
{
	const LocationConfig* best = nullptr;
	size_t bestLen = 0;
	for (const LocationConfig& loc : server.Locations) {
		std::string locPath = stripTrailingSlash(loc.Path);
		if (locationMatches(uri, locPath) && (best == nullptr || locPath.size() > bestLen)) {
			best = &loc;
			bestLen = locPath.size();
		}
	}
	return best;
}

// Joins a directory and a URI part without doubling or losing the '/'
static std::string joinPath(std::string base, const std::string& rest)
{
	base = stripTrailingSlash(base);
	if (rest.empty())
		return base;
	if (base == "/")
		return rest;
	return base + rest;   // rest always starts with '/'
}

// Maps the URI to a path on disk. Like in the subject:
//   location /kapouet { root /tmp/www; }   ->   /kapouet/pouic/toto  =>  /tmp/www/pouic/toto
// If the location has no root of its own, the server root is used with the FULL uri:
//   root www;   ->   /files/hello.txt  =>  www/files/hello.txt
static std::string mapToDisk(const std::string& uri, const LocationConfig* loc, const ServerConfig& server)
{
	if (loc && loc->Root) {
		std::string locPath = stripTrailingSlash(loc->Path);
		std::string rest = (locPath == "/") ? uri : uri.substr(locPath.size());
		return joinPath(*loc->Root, rest);
	}
	return joinPath(server.Root, uri);
}

static bool methodAllowed(HttpMethod method, const LocationConfig* loc)
{
	// No location, or a location without allow_methods: everything we implement is allowed
	if (!loc || loc->AllowedMethods.empty())
		return true;
	if (loc->AllowedMethods.contains(methodToString(method)))
		return true;
	// HEAD is just GET without the body
	// return method == HttpMethod::HEAD && loc->AllowedMethods.contains("GET");
	return false;
}

static std::string buildAllowHeader(const LocationConfig* loc)
{
	std::string allow;
	for (const std::string& m : loc->AllowedMethods) {
		if (!allow.empty())
			allow += ", ";
		allow += m;
	}
	return allow;
}

static RouteResult error(RouteResult r, int code)
{
	r.action = RouteAction::Error;
	r.statusCode = code;
	return r;
}

static RouteResult redirect(RouteResult r, int code, const std::string& target)
{
	r.action = RouteAction::Redirect;
	r.statusCode = code;
	r.redirectTarget = target;
	return r;
}

// Returns the interpreter configured for this file's extension, or nullptr if it's not a CGI script
static const std::string* findCgiInterpreter(const RouteResult& r)
{
	if (!r.location)
		return nullptr;
	auto it = r.location->CgiHandlers.find(std::filesystem::path(r.fsPath).extension().string());
	return it == r.location->CgiHandlers.end() ? nullptr : &it->second;
}

static RouteResult routeCgi(RouteResult r, const std::string& interpreter)
{
	struct stat st;
	if (stat(r.fsPath.c_str(), &st) != 0)
		return error(r, 404);
	// The interpreter reads the script, so it needs R_OK, not X_OK
	if (!S_ISREG(st.st_mode) || access(r.fsPath.c_str(), R_OK) != 0)
		return error(r, 403);

	r.action = RouteAction::Cgi;
	r.cgiInterpreter = interpreter;
	return r;
}

// ─────────────────────────── per-method decisions ───────────────────────────

static RouteResult routeGet(RouteResult r, const HttpRequest& request)
{
	struct stat st;
	if (stat(r.fsPath.c_str(), &st) != 0)
		return error(r, 404);

	if (S_ISDIR(st.st_mode)) {
		// "/files" is a directory -> send the browser to "/files/" first,
		// otherwise relative links inside index.html / the autoindex page break
		if (!r.uriPath.ends_with("/")) {
			std::string target = r.uriPath + "/";
			if (!request.Query.empty())
				target += "?" + request.Query;
			return redirect(r, 301, target);
		}

		std::string index = (r.location && r.location->Index) ? *r.location->Index : r.server->Index;
		if (!index.empty()) {
			std::string indexPath = joinPath(r.fsPath, "/" + index);
			if (stat(indexPath.c_str(), &st) == 0 && S_ISREG(st.st_mode)) {
				if (access(indexPath.c_str(), R_OK) != 0)
					return error(r, 403);
				r.fsPath = indexPath;
				// if found cgi interpreter for index do that instead of serving a static page
				if (const std::string* interpreter = findCgiInterpreter(r)){
	// the script is the index file, not the directory
					r.uriPath += index;
					return routeCgi(r, *interpreter);
				}
				r.action = RouteAction::StaticFile;
				return r;
			}
		}

		bool autoindex = (r.location && r.location->Autoindex) ? *r.location->Autoindex : r.server->Autoindex;
		if (autoindex) {
			r.action = RouteAction::Autoindex;
			return r;
		}
		return error(r, 404);   // directory, no index, no autoindex
	}

	if (!S_ISREG(st.st_mode) || access(r.fsPath.c_str(), R_OK) != 0)
		return error(r, 403);

	r.action = RouteAction::StaticFile;
	return r;
}

static RouteResult routePost(RouteResult r)
{
	if (!r.location || !r.location->UploadStore)
		return error(r, 403);   // nothing configured that can take a POST here

	r.fsPath = r.location->UploadStore->string();
	struct stat st;
	if (stat(r.fsPath.c_str(), &st) != 0 || !S_ISDIR(st.st_mode)
		|| access(r.fsPath.c_str(), W_OK) != 0)
		return error(r, 500);   // config points to a directory we can't use

	r.action = RouteAction::Upload;
	return r;
}

static RouteResult routeDelete(RouteResult r)
{
	// If this location stores uploads, DELETE /upload/a.txt removes <upload_store>/a.txt,
	// so you can delete what you uploaded.
	if (r.location && r.location->UploadStore) {
		std::string locPath = stripTrailingSlash(r.location->Path);
		std::string rest = (locPath == "/") ? r.uriPath : r.uriPath.substr(locPath.size());
		r.fsPath = joinPath(r.location->UploadStore->string(), rest);
	}

	struct stat st;
	if (stat(r.fsPath.c_str(), &st) != 0)
		return error(r, 404);
	if (!S_ISREG(st.st_mode))
		return error(r, 403);   // we don't delete directories

	r.action = RouteAction::Delete;
	return r;
}



// ─────────────────────────── the router ───────────────────────────

static bool resolveLocation(const HttpRequest& request, const ServerConfig& server, RouteResult& r)
{
	r.server = &server;
	std::string decoded;
	if (!percentDecode(request.Path, decoded) || !normalizePath(decoded, r.uriPath))
		return false;
	r.location = findLocation(r.uriPath, server);
	return true;
}

static std::size_t effectiveBodyLimit(const RouteResult& r)
{
	if (r.location && r.location->ClientMaxBodySize)
		return *r.location->ClientMaxBodySize;
	return r.server->ClientMaxBodySize;
}

std::optional<std::size_t> Router::getBodyLimit(const HttpRequest& request, const ServerConfig& server)
{
	RouteResult r;
	if (!resolveLocation(request, server, r))
		return std::nullopt;
	return effectiveBodyLimit(r);
}

RouteResult Router::route(const HttpRequest& request, const ServerConfig& server)
{
	RouteResult r;
	if (!resolveLocation(request, server, r))
		return error(r, 400);

	// 3. "return 301 /new;" wins over everything else
	if (r.location && r.location->Redirect)
		return redirect(r, r.location->Redirect->first, r.location->Redirect->second);

	// 4. Is this method allowed here?
	if (!methodAllowed(request.Method, r.location)) {
		r.allowHeader = buildAllowHeader(r.location);
		return error(r, 405);
	}

	// 5. Body too big? (0 = no limit)
	size_t maxBody = effectiveBodyLimit(r);
	if (maxBody != 0 && request.Body.size() > maxBody)
		return error(r, 413);

	// 6. Where does this point to on disk?
	r.fsPath = mapToDisk(r.uriPath, r.location, server);

	// 7. Is it a CGI script? (DELETE is not: that removes the file instead of running it)
	if (request.Method == HttpMethod::GET || request.Method == HttpMethod::HEAD
		|| request.Method == HttpMethod::POST) {
		if (const std::string* interpreter = findCgiInterpreter(r))
			return routeCgi(r, *interpreter);
	}

	// 8. Decide per method
	switch (request.Method) {
		case HttpMethod::GET:
		case HttpMethod::HEAD:   return routeGet(r, request);
		case HttpMethod::POST:   return routePost(r);
		case HttpMethod::DELETE: return routeDelete(r);
		default:                 return error(r, 501);
	}
}

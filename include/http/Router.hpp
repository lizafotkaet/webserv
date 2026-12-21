#pragma once

#include <optional>
#include <string>
#include "config/ServerConfig.hpp"
#include "config/LocationConfig.hpp"
#include "http/HttpRequest.hpp"

// What the server should do with a request.
// The router only DECIDES; the handlers (GET/POST/DELETE/autoindex/CGI) do the actual work.
enum class RouteAction {
	StaticFile,   // send the file at fsPath (GET/HEAD)
	Autoindex,    // generate a directory listing of fsPath (GET/HEAD)
	Redirect,     // send statusCode + "Location: redirectTarget"
	Upload,       // POST: store the body inside the directory fsPath
	Delete,       // DELETE: remove the file at fsPath
	Cgi,          // run the script at fsPath with cgiInterpreter (GET/HEAD/POST)
	Error         // send the error page for statusCode
};

struct RouteResult {
	RouteAction           action = RouteAction::Error;
	int                   statusCode = 200;      // 200 for normal actions, 3xx for Redirect, 4xx/5xx for Error
	const ServerConfig*   server{nullptr};      // needed later for error_page lookup
	const LocationConfig* location{nullptr};    // nullptr = no location block matched, server defaults apply
	std::string           uriPath;               // decoded + normalized request path, e.g. "/files/docs/"
	std::string           fsPath;                // where on disk this points to, e.g. "www/files/docs/index.html"
	std::string           redirectTarget;        // only for Redirect
	std::string           allowHeader;           // only for 405: value for the "Allow:" header, e.g. "GET, POST"
	std::string           cgiInterpreter;        // only for Cgi: program that runs fsPath, e.g. "/usr/bin/python3"
};

namespace Router {
	std::optional<std::size_t> getBodyLimit(const HttpRequest& request, const ServerConfig& server);
	RouteResult route(const HttpRequest& request, const ServerConfig& server);
}

bool		percentDecode(const std::string& in, std::string& out);
bool		normalizePath(const std::string& in, std::string& out);
std::string stripTrailingSlash(std::string s);

// helpersssss

std::string	methodToString(HttpMethod m);
int			hexValue(char c);
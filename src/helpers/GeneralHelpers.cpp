#include "helpers/GeneralHelpers.hpp"
#include <iostream>
#include <fstream>
#include <sstream>

std::string_view GeneralHelpers::HttpStatusReason(HttpStatusCode code)
{
	switch (code) {
		case HttpStatusCode::OK: return "OK";
		case HttpStatusCode::CREATED: return "Created";
		case HttpStatusCode::NO_CONTENT: return "No Content";
		case HttpStatusCode::MOVED_PERMANENTLY: return "Moved Permanently";
		case HttpStatusCode::FOUND: return "Found";
		case HttpStatusCode::SEE_OTHER: return "See Other";
		case HttpStatusCode::TEMPORARY_REDIRECT: return "Temporary Redirect";
		case HttpStatusCode::PERMANENT_REDIRECT: return "Permanent Redirect";
		case HttpStatusCode::BAD_REQUEST: return "Bad Request";
		case HttpStatusCode::FORBIDDEN: return "Forbidden";
		case HttpStatusCode::NOT_FOUND: return "Not Found";
		case HttpStatusCode::METHOD_NOT_ALLOWED: return "Method Not Allowed";
		case HttpStatusCode::REQUEST_TIMEOUT: return "Request Timeout";
		case HttpStatusCode::CONFLICT: return "Conflict";
		case HttpStatusCode::LENGTH_REQUIRED: return "Length Required";
		case HttpStatusCode::CONTENT_TOO_LARGE: return "Content Too Large";
		case HttpStatusCode::URI_TOO_LONG: return "URI Too Long";
		case HttpStatusCode::UNSUPPORTED_MEDIA_TYPE: return "Unsupported Media Type";
		case HttpStatusCode::HEADER_TOO_LARGE: return "Request Header Fields Too Large";
		case HttpStatusCode::INTERNAL_SERVER_ERROR: return "Internal Server Error";
		case HttpStatusCode::NOT_IMPLEMENTED: return "Not Implemented";
		case HttpStatusCode::BAD_GATEWAY: return "Bad Gateway";
		case HttpStatusCode::SERVICE_UNAVAILABLE: return "Service Unavailable";
		case HttpStatusCode::GATEWAY_TIMEOUT: return "Gateway Timeout";
		case HttpStatusCode::UNSUPPORTED_VERSION: return "HTTP Version Not Supported";
		case HttpStatusCode::UNKNOWN: break;
	}
	return "Unknown";
}

std::optional<std::string> GeneralHelpers::ReadFile(const std::string& path)
{
	std::ifstream file(path, std::ios::binary);
	if (!file)
		return std::nullopt;
	std::ostringstream contents;
	contents << file.rdbuf();
	if (file.bad())
		return std::nullopt;
	return contents.str();
}
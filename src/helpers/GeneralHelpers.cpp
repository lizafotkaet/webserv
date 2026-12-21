#include "helpers/GeneralHelpers.hpp"
#include <iostream>
#include <fstream>
#include <sstream>
#include <filesystem>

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
	std::error_code ec;
	if (!std::filesystem::is_regular_file(path, ec))
		return std::nullopt;
	std::ifstream file(path, std::ios::binary);
	if (!file)
		return std::nullopt;
	std::ostringstream contents;
	contents << file.rdbuf();
	if (file.bad())
		return std::nullopt;
	return contents.str();
}

std::string GeneralHelpers::EscapeHtml(std::string_view in)
{
	std::string out;
	out.reserve(in.size());
	for (char c : in) {
		switch (c) {
			case '&': out += "&amp;"; break;
			case '<': out += "&lt;"; break;
			case '>': out += "&gt;"; break;
			case '"': out += "&quot;"; break;
			case '\'': out += "&#39;"; break;
			default: out += c;
		}
	}
	return out;
}

std::string GeneralHelpers::UrlEncode(std::string_view in)
{
	static const char hex[] = "0123456789ABCDEF";
	std::string out;
	out.reserve(in.size());
	for (unsigned char c : in) {
		if (std::isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~')
			out += static_cast<char>(c);
		else {
			out += '%';
			out += hex[c >> 4];
			out += hex[c & 0x0F];
		}
	}
	return out;
}

bool GeneralHelpers::WriteFile(const std::string& path, std::string_view contents)
{
	std::ofstream file(path, std::ios::binary | std::ios::trunc);
	if (!file)
		return false;
	file.write(contents.data(), static_cast<std::streamsize>(contents.size()));
	file.close();
	return !file.fail();
}
// A dedicated tolower function at last!
std::string GeneralHelpers::ToLower(std::string_view in)
{
	std::string out(in);
	for (char& c : out)
		if (c >= 'A' && c <= 'Z')
			c += 'a' - 'A';
	return out;
}

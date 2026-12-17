#pragma once
#include <string>
#include <optional>
#include "http/HttpStatusCode.hpp"

class GeneralHelpers {
	public:
	static std::string_view HttpStatusReason(HttpStatusCode code);
	static std::optional<std::string> ReadFile(const std::string& path);
	static std::string EscapeHtml(std::string_view in);
	static std::string UrlEncode(std::string_view in);
	static bool WriteFile(const std::string& path, std::string_view contents);
	static std::string ToLower(std::string_view in);
};
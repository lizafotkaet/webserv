#pragma once
#include <string>
#include <optional>
#include "http/HttpStatusCode.hpp"

class GeneralHelpers {
	public:
	static std::string_view HttpStatusReason(HttpStatusCode code);
	static std::optional<std::string> ReadFile(const std::string& path);
};
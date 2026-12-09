#pragma once
#include <string>
#include <unordered_set>
#include <array>
#include <tuple>
#include "config/ConfigDirectiveType.hpp"
#include "config/ConfigDirectiveLevel.hpp"
#include "config/ConfigDirective.hpp"

class ConfigHelpers {
	public:
	static bool isValidDirectiveNameChar(char c);
	static bool isWhiteSpace(char c);
	static bool skipWhiteSpace(const std::string &s, std::size_t &index, std::size_t &lineCount);
	static bool findDirectiveStart(const std::string &s, std::size_t &index, std::size_t &lineCount);
	static std::string_view getDirectiveName(const std::string &s, std::size_t &index);
	static ConfigDirectiveType getDirectiveType(std::string_view sv, ConfigDirectiveLevel level);
	static ConfigDirective getDirectiveFromName(std::string_view sv);
	static std::tuple<bool, std::string_view> getBlockDirective(const std::string &s, std::size_t &index, std::size_t &lineCount);
	private:
	static inline const std::unordered_set<std::string_view> TOPLEVEL_BLOCK_DIRECTIVES = {"server"};
	static inline const std::unordered_set<std::string_view> SERVER_SIMPLE_DIRECTIVES 
				= {"listen", "server_name", "error_page", "root", "index", "autoindex", "client_max_body_size"};
	static inline const std::unordered_set<std::string_view> SERVER_BLOCK_DIRECTIVES = {"location"};
	static inline const std::unordered_set<std::string_view> LOCATION_SIMPLE_DIRECTIVES 
				= {"root", "index", "autoindex", "client_max_body_size", "allow_methods", "return", "upload_store", "cgi"};
	static inline const auto ALL_DIRECTIVES = std::to_array<std::string_view>({"server", "location", "listen",
				"server_name", "error_page", "client_max_body_size", "root", "index", "autoindex", "allow_methods",
				"return", "upload_store", "cgi"});
};
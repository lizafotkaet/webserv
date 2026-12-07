#pragma once
#include <string>
#include <unordered_set>
#include "config/ConfigDirectiveType.hpp"
#include "config/ConfigDirectiveLevel.hpp"

class ConfigHelpers {
	public:
	static bool isValidDirectiveNameChar(char c);
	static bool isWhiteSpace(char c);
	static bool skipWhiteSpace(const std::string &s, std::size_t &index, std::size_t &lineCount);
	static bool findDirectiveStart(const std::string &s, std::size_t &index, std::size_t &lineCount);
	static void skipComment(const std::string &s, std::size_t &index, std::size_t &lineCount);
	static std::string_view getDirectiveName(const std::string &s, std::size_t &index);
	static ConfigDirectiveType getDirectiveType(std::string_view sv, ConfigDirectiveLevel level);
	private:
	static inline const std::unordered_set<std::string_view> TOPLEVEL_BLOCK_DIRECTIVES = {"server"};
	static inline const std::unordered_set<std::string_view> SERVER_SIMPLE_DIRECTIVES 
				= {"listen", "server_name", "error_page", "root", "index", "autoindex", "client_max_body_size"};
	static inline const std::unordered_set<std::string_view> SERVER_BLOCK_DIRECTIVES = {"location"};
	static inline const std::unordered_set<std::string_view> LOCATION_SIMPLE_DIRECTIVES 
				= {"root", "index", "autoindex", "client_max_body_size", "allow_methods", "return", "upload_store", "cgi"};
};
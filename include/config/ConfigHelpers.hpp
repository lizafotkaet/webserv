#pragma once
#include <string>
#include <string_view>
#include <unordered_set>
#include <array>
#include <tuple>
#include <vector>
#include <optional>
#include "config/ConfigDirectiveType.hpp"
#include "config/ConfigDirectiveLevel.hpp"
#include "config/ConfigDirective.hpp"
#include "config/ListenAddress.hpp"

class ConfigHelpers {
	public:
	static bool isValidDirectiveNameChar(char c);
	static bool isWhiteSpace(char c);
	static bool isTokenChar(char c);
	static bool skipWhiteSpace(std::string_view s, std::size_t &index, std::size_t &lineCount);
	static bool findDirectiveStart(std::string_view s, std::size_t &index, std::size_t &lineCount);
	static std::string_view getDirectiveName(std::string_view s, std::size_t &index);
	static ConfigDirectiveType getDirectiveType(std::string_view sv, ConfigDirectiveLevel level);
	static ConfigDirective getDirectiveFromName(std::string_view sv);
	static std::string_view getToken(std::string_view s, std::size_t &index);
	static std::tuple<bool, std::string_view> getBlockDirective(std::string_view s, std::size_t &index, std::size_t &lineCount);
	static std::tuple<bool, std::vector<std::string_view>> getSimpleDirectiveArgs(std::string_view s,
									std::size_t &index, std::size_t &lineCount);
	static std::optional<ListenAddress> parseListen(std::string_view sv);
	static std::optional<std::size_t> parseSize(std::string_view sv);
	static std::optional<bool> parseOnOff(std::string_view sv);
	static bool isValidMethod(std::string_view sv);
	private:
	static inline const std::unordered_set<std::string_view> TOPLEVEL_BLOCK_DIRECTIVES = {"server"};
	static inline const std::unordered_set<std::string_view> SERVER_SIMPLE_DIRECTIVES
				= {"listen", "error_page", "root", "index", "autoindex", "client_max_body_size"};
	static inline const std::unordered_set<std::string_view> SERVER_BLOCK_DIRECTIVES = {"location"};
	static inline const std::unordered_set<std::string_view> LOCATION_SIMPLE_DIRECTIVES
				= {"root", "index", "autoindex", "client_max_body_size", "allow_methods", "return", "upload_store", "cgi"};
	static inline const std::unordered_set<std::string_view> VALID_METHODS = {"GET", "HEAD", "POST", "DELETE"};
	static inline const auto ALL_DIRECTIVES = std::to_array<std::string_view>({"server", "location", "listen",
				"error_page", "client_max_body_size", "root", "index", "autoindex", "allow_methods",
				"return", "upload_store", "cgi"});
};

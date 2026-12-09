#include "config/ConfigHelpers.hpp"
#include <algorithm>

// Matches only characters that can be part of a directive name that we support
bool ConfigHelpers::isValidDirectiveNameChar(char c) {
	return ((c >= 'a' && c <= 'z') || c == '_');
}

// Matches only whitespace characters (space, carriage return, newline, tab)
bool ConfigHelpers::isWhiteSpace(char c) {
	return (c == ' ' || c == '\r' || c == '\n' || c == '\t');
}

// Skips all whitespace in a string and puts the iteration index past the whitespace
// Returns whether it skipped anything and also increases line count
bool ConfigHelpers::skipWhiteSpace(const std::string &s, std::size_t &index, std::size_t &lineCount) {
	bool skipped = false;
	for (; index < s.length(); index++) {
		if (!isWhiteSpace(s[index])) return skipped;
		if (s[index] == '\n') lineCount++;
		skipped = true;
	}
	return skipped;
}

// Finds the first character of a directive and puts the interation index there, also increases linecount
// Only returns true if a valid character was actually found
bool ConfigHelpers::findDirectiveStart(const std::string &s, std::size_t &index, std::size_t &lineCount) {
	while (index < s.length()) {
		skipWhiteSpace(s, index, lineCount);
		if (!isValidDirectiveNameChar(s[index])) return false;
		else return true;
	}
}

// Returns a string holding the name of a directive, does not guarantee it's a recognized directive
std::string_view ConfigHelpers::getDirectiveName(const std::string &s, std::size_t &index) {
	std::size_t start = index;
	for(; index < s.length(); index++) {
		if (isValidDirectiveNameChar(s[index])) continue;
		else break;
	}
	return std::string_view(s.data() + start, index - start);
}

ConfigDirective ConfigHelpers::getDirectiveFromName(std::string_view sv) {
	auto iter = std::find(ALL_DIRECTIVES.begin(), ALL_DIRECTIVES.end(), sv);
	if (iter == ALL_DIRECTIVES.end()) return ConfigDirective::UNKNOWN;
	return static_cast<ConfigDirective>(std::distance(ALL_DIRECTIVES.begin(), iter) + 1);
}

// Returns the type of directive based on the string passed, UNKNOWN if not recognized, otherwise either BLOCK or SIMPLE
ConfigDirectiveType ConfigHelpers::getDirectiveType(std::string_view sv, ConfigDirectiveLevel level) {
	if (level == ConfigDirectiveLevel::TOPLEVEL) {
		if (TOPLEVEL_BLOCK_DIRECTIVES.count(sv)) return ConfigDirectiveType::BLOCK;
	}
	else if (level == ConfigDirectiveLevel::SERVER) {
		if (SERVER_BLOCK_DIRECTIVES.count(sv)) return ConfigDirectiveType::BLOCK;
		if (SERVER_SIMPLE_DIRECTIVES.count(sv)) return ConfigDirectiveType::SIMPLE;
	}
	else if (level == ConfigDirectiveLevel::LOCATION) {
		if (LOCATION_SIMPLE_DIRECTIVES.count(sv)) return ConfigDirectiveType::SIMPLE;
	}
	return ConfigDirectiveType::UNKNOWN;
}

std::tuple<bool, std::string_view> ConfigHelpers::getBlockDirective(const std::string &s,
									std::size_t &index, std::size_t &lineCount) {
	skipWhiteSpace(s, index, lineCount);
	if (s[index] != '{') return { false, "" };
	std::size_t start = ++index;
}
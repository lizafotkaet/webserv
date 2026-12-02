#include "config/ConfigHelpers.hpp"
#include <find

bool ConfigHelpers::isValidDirectiveNameChar(char c) {
	return ((c >= 'a' && c <= 'z') || c == '_');
}

bool ConfigHelpers::isWhiteSpace(char c) {
	return (c == ' ' || c == '\r' || c == '\n' || c == '\t');
}

bool ConfigHelpers::skipWhiteSpace(const std::string &s, std::size_t &index, std::size_t &lineCount) {
	bool skipped = false;
	for (; index < s.length(); index++) {
		if (!isWhiteSpace(s[index])) return skipped;
		if (s[index] == '\n') lineCount++;
		skipped = true;
	}
	return skipped;
}

bool ConfigHelpers::findDirectiveStart(const std::string &s, std::size_t &index, std::size_t &lineCount) {
	while (index < s.length()) {
		skipWhiteSpace(s, index, lineCount);
		if (!isValidDirectiveNameChar(s[index])) {
			if (s[index] == '#') skipComment(s, index, lineCount);
			else return false;
		}
		else return true;
	}
}

std::string_view ConfigHelpers::getDirectiveName(const std::string &s, std::size_t &index) {
	std::size_t start = index;
	for(; index < s.length(); index++) {
		if (isValidDirectiveNameChar(s[index])) continue;
		else break;
	}
	return std::string_view(s.data() + start, index - start);
}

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

void ConfigHelpers::skipComment(const std::string &s, std::size_t &index, std::size_t &lineCount) {
	if (s[index] != '#') return;
	for (; index < s.length(); index++) {
		if (s[index] == '\n') {
			lineCount++;
			index++;
			return;
		}
	}
}
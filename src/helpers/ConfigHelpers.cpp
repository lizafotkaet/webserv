#include "config/ConfigHelpers.hpp"
#include "helpers/WSConvert.hpp"
#include <algorithm>
#include <limits>

// Matches only characters that can be part of a directive name that we support
bool ConfigHelpers::isValidDirectiveNameChar(char c) {
	return ((c >= 'a' && c <= 'z') || c == '_');
}

// Matches only whitespace characters (space, carriage return, newline, tab)
bool ConfigHelpers::isWhiteSpace(char c) {
	return (c == ' ' || c == '\r' || c == '\n' || c == '\t');
}

// Matches characters that can be part of an argument: anything except whitespace and the characters
// that end a directive or open/close a block
bool ConfigHelpers::isTokenChar(char c) {
	return (!isWhiteSpace(c) && c != ';' && c != '{' && c != '}');
}

// Skips all whitespace in a string and puts the iteration index past the whitespace
// Returns whether it skipped anything and also increases line count
bool ConfigHelpers::skipWhiteSpace(std::string_view s, std::size_t &index, std::size_t &lineCount) {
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
// If it returns false, index is either at the end of the string or on the character that's not valid
bool ConfigHelpers::findDirectiveStart(std::string_view s, std::size_t &index, std::size_t &lineCount) {
	skipWhiteSpace(s, index, lineCount);
	return (index < s.length() && isValidDirectiveNameChar(s[index]));
}

// Returns a string holding the name of a directive, does not guarantee it's a recognized directive
std::string_view ConfigHelpers::getDirectiveName(std::string_view s, std::size_t &index) {
	std::size_t start = index;
	for(; index < s.length(); index++) {
		if (isValidDirectiveNameChar(s[index])) continue;
		else break;
	}
	return s.substr(start, index - start);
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

// Returns a single argument starting at index and puts the index past it
// Returns an empty view if there's no argument at index
std::string_view ConfigHelpers::getToken(std::string_view s, std::size_t &index) {
	std::size_t start = index;
	while (index < s.length() && isTokenChar(s[index]))
		index++;
	return s.substr(start, index - start);
}

// Basically just tries to give you a string view with the whole block { } in it
// also adjusts the index and linecount accordingly etc like everything else
std::tuple<bool, std::string_view> ConfigHelpers::getBlockDirective(std::string_view s,
									std::size_t &index, std::size_t &lineCount) {
	skipWhiteSpace(s, index, lineCount);
	if (index >= s.length() || s[index] != '{') return { false, "" };
	std::size_t open = index;
	std::size_t depth = 1;
	for (std::size_t i = open + 1; i < s.length(); i++) {
		if (s[i] == '{') depth++;
		else if (s[i] == '}' && --depth == 0) {
			index = i + 1;
			return { true, s.substr(open + 1, i - open - 1) };
		}
	}
	return { false, "" };
}

// Tries to return all arguments of a simple directive
// same index crap applies here too
std::tuple<bool, std::vector<std::string_view>> ConfigHelpers::getSimpleDirectiveArgs(std::string_view s,
									std::size_t &index, std::size_t &lineCount) {
	std::vector<std::string_view> args;
	while (true) {
		skipWhiteSpace(s, index, lineCount);
		if (index >= s.length() || s[index] == '{' || s[index] == '}') return { false, args };
		if (s[index] == ';') {
			index++;
			return { true, args };
		}
		args.push_back(getToken(s, index));
	}
}

// Parses "8080" or "host:8080", a port on its own listens on every address (0.0.0.0)
std::optional<ListenAddress> ConfigHelpers::parseListen(std::string_view sv) {
	std::size_t colon = sv.rfind(':');
	std::string_view host = (colon == std::string_view::npos) ? "0.0.0.0" : sv.substr(0, colon);
	std::string_view portStr = (colon == std::string_view::npos) ? sv : sv.substr(colon + 1);
	if (host.empty()) return std::nullopt;
	auto port = WSConvert::TryParseNum<unsigned int>(portStr);
	if (!port || *port < 1 || *port > 65535) return std::nullopt;
	return ListenAddress{ std::string(host), static_cast<std::uint16_t>(*port) };
}

// Parses a size in bytes with an optional k, m or g suffix (any case), like "1000", "10k" or "1M"
std::optional<std::size_t> ConfigHelpers::parseSize(std::string_view sv) {
	std::size_t multiplier = 1;
	if (!sv.empty()) {
		char last = sv.back();
		if (last == 'k' || last == 'K') multiplier = 1024;
		else if (last == 'm' || last == 'M') multiplier = 1024 * 1024;
		else if (last == 'g' || last == 'G') multiplier = 1024 * 1024 * 1024;
		if (multiplier != 1) sv.remove_suffix(1);
	}
	auto value = WSConvert::TryParseNum<std::size_t>(sv);
	if (!value || *value > std::numeric_limits<std::size_t>::max() / multiplier) return std::nullopt;
	return *value * multiplier;
}

// Parses "on" or "off"
std::optional<bool> ConfigHelpers::parseOnOff(std::string_view sv) {
	if (sv == "on") return true;
	if (sv == "off") return false;
	return std::nullopt;
}

// Matches the method names the router knows about
bool ConfigHelpers::isValidMethod(std::string_view sv) {
	return VALID_METHODS.count(sv) > 0;
}

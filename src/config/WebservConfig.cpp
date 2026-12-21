#include "config/WebservConfig.hpp"
#include "config/ConfigHelpers.hpp"
#include "helpers/WSConvert.hpp"
#include "helpers/GeneralHelpers.hpp"
#include <stdexcept>

WebservConfig::WebservConfig(const std::string& path) {
	parseConfigFile(path);
}

// Main error function, we never return from this function so we warn compiler about it
[[noreturn]] static void configError(std::size_t line, const std::string& message) {
	throw std::runtime_error("config error on line " + std::to_string(line) + ": " + message);
}

// Will throw an error if a directive's arg count doesn't fall within the expectations
// This is mostly here because we gotta check for that a hundred times and we don't wanna keep
// redoing all that logic
static void expectArgCount(std::string_view name, const std::vector<std::string_view>& args,
							std::size_t line, std::size_t min, std::size_t max) {
	// If arg numbers are fine, we just leave without error!
	if (args.size() >= min && args.size() <= max) return;
	// build a fancy error string in an admittedly rather unreadable ternary, but it's late sorry
	std::string expected = (min == max) ? std::to_string(min) : (max == SIZE_MAX)
		? "at least " + std::to_string(min) : std::to_string(min) + " to " + std::to_string(max);
	// call main error function to throw the exception
	configError(line, "'" + std::string(name) + "' takes " + expected + " argument(s), got " + std::to_string(args.size()));
}

// Throw error if a directive that can't be repeated, is repeated
static void expectOnce(std::string_view name, ConfigDirective dire, std::set<ConfigDirective>& seen, std::size_t line) {
	if (!seen.insert(dire).second)
		configError(line, "duplicate '" + std::string(name) + "'");
}

// Throw error if uh, a curly bracket is never closed
// or never even opened! both are bad and invalid
static void blockError(std::string_view s, std::size_t index, std::size_t line, std::string_view name) {
	if (index < s.length() && s[index] == '{')
		configError(line, "the '{' of '" + std::string(name) + "' is never closed");
	configError(line, "expected '{' after '" + std::string(name) + "'");
}

// This big guy basically loops through all server blocks in the config file
void WebservConfig::parseConfigFile(const std::string& path) {
	// we start by reading the file, obviously
	std::optional<std::string> content = GeneralHelpers::ReadFile(path);
	// and error out of this if that fails
	if (!content) throw std::runtime_error("could not read config file '" + path + "'");

	// the * extracting from an optional is a cool feature
	std::string_view s = *content;
	std::size_t index = 0;
	std::size_t lineCount = 1;

	while (true) {
		// If we can't find the start of a directive, something's wrong! throw error yay
		if (!ConfigHelpers::findDirectiveStart(s, index, lineCount)) {
			if (index >= s.length()) break;
			configError(lineCount, std::string("unexpected character '") + s[index] + "'");
		}
		std::size_t direLine = lineCount;
		// extract the potential directive name
		std::string_view direName = ConfigHelpers::getDirectiveName(s, index);
		// turn it into an actual ConfigDirective
		ConfigDirective dire = ConfigHelpers::getDirectiveFromName(direName);
		// check if it was a valid one, error if not
		if (dire == ConfigDirective::UNKNOWN)
			configError(direLine, "unknown directive '" + std::string(direName) + "'");
		// check if this directive is allowed in this (top) level, throw error if not
		if (ConfigHelpers::getDirectiveType(direName, ConfigDirectiveLevel::TOPLEVEL) != ConfigDirectiveType::BLOCK)
			configError(direLine, "'" + std::string(direName) + "' is not allowed outside of a server block");

		// extract block from the string
		auto [found, body] = ConfigHelpers::getBlockDirective(s, index, lineCount);
		// if something went wrong, probably its just invalid, we throw an appropriate error
		if (!found) blockError(s, index, lineCount, direName);
		// parse the server block and put it into our list of configs
		// if anything goes wrong in parsing later, it will just throw an error there
		// so no need to care here
		Configs.push_back(parseServerBlock(body, lineCount));
	}
	// it is possible a config file just has no server blocks at all which... well thats bad throw error
	if (Configs.empty()) configError(lineCount, "no server blocks found");
}

// Parses the contents of one server block into a ServerConfig
ServerConfig WebservConfig::parseServerBlock(std::string_view s, std::size_t &lineCount) {
	ServerConfig server;
	// Set defaults, these can be overridden of course
	server.ClientMaxBodySize = DEFAULT_CLIENT_MAX_BODY_SIZE;
	server.Root = "./examples/default/www";
	server.Index = "index.html";

	// this list of directives is used to keep track of whether they repeat
	// which some of them are not allowed to do
	std::set<ConfigDirective> seen;
	std::size_t blockLine = lineCount;
	std::size_t index = 0;

	// keep trying to find new directives inside the server block until we reach the end of it
	while (true) {
		// same as before, if no directive is found we throw error
		if (!ConfigHelpers::findDirectiveStart(s, index, lineCount)) {
			if (index >= s.length()) break;
			configError(lineCount, std::string("unexpected character '") + s[index] + "'");
		}
		// same stuff, keep track of line count, get directive name, turn into proper directive, etcetcece
		std::size_t direLine = lineCount;
		std::string_view direName = ConfigHelpers::getDirectiveName(s, index);
		ConfigDirective dire = ConfigHelpers::getDirectiveFromName(direName);
		if (dire == ConfigDirective::UNKNOWN)
			configError(direLine, "unknown directive '" + std::string(direName) + "'");

		// also same, check if the directive is allowed in this block
		ConfigDirectiveType type = ConfigHelpers::getDirectiveType(direName, ConfigDirectiveLevel::SERVER);
		if (type == ConfigDirectiveType::UNKNOWN)
			configError(direLine, "'" + std::string(direName) + "' is not allowed in a server block");

		// if block inside server, it's gotta be location
		if (type == ConfigDirectiveType::BLOCK) {
			ConfigHelpers::skipWhiteSpace(s, index, lineCount);
			// only argument is path, try to get it
			std::string_view path = ConfigHelpers::getToken(s, index);
			// return error if something wrong with path
			if (path.empty()) configError(direLine, "'location' needs a path");
			if (!path.starts_with('/')) configError(direLine, "location path '" + std::string(path) + "' must start with '/'");
			// go through all existing locations to see if this path already exists, in which case thats an error
			for (const LocationConfig& existing : server.Locations)
				if (existing.Path == path) configError(direLine, "duplicate location '" + std::string(path) + "'");
			
			// same as in toplevel, we just try grab the block and parse it after
			auto [found, body] = ConfigHelpers::getBlockDirective(s, index, lineCount);
			// return error if the block is invalid somehow
			if (!found) blockError(s, index, lineCount, direName);
			// parse and add to the list of locations, errors can be thrown from the parse func
			server.Locations.push_back(parseLocationBlock(path, body, lineCount));
			// skip the rest of what's in loop cus we're done here boii
			continue;
		}
		// tries to get the arguments from whatever simple directive we found
		auto [ok, args] = ConfigHelpers::getSimpleDirectiveArgs(s, index, lineCount);
		// throw error if the directive is formatted wrong
		if (!ok) configError(direLine, "missing ';' after '" + std::string(direName) + "'");
		// try to apply the directive to the server config
		// also takes care of further validation and throws errors where needed etc
		applyServerDirective(server, dire, direName, args, direLine, seen);
	}
	// we require at least one listen directive otherwise the server block doesn't do anything
	// it defaults to something in nginx but we're not nginx
	if (server.Listens.empty()) configError(blockLine, "server block has no 'listen' directive");
	// and finally, we have a ServerConfig with stuff in it! yay
	return server;
}

// Parses the contents of one location block into a LocationConfig
LocationConfig WebservConfig::parseLocationBlock(std::string_view path, std::string_view s, std::size_t &lineCount) {
	LocationConfig location;
	location.Path = path;

	// again, used to keep track of directives we've already encountered in case they can't be repeated
	std::set<ConfigDirective> seen;
	std::size_t index = 0;

	// keep trying to find directives
	while (true) {
		if (!ConfigHelpers::findDirectiveStart(s, index, lineCount)) {
			if (index >= s.length()) break;
			configError(lineCount, std::string("unexpected character '") + s[index] + "'");
		}
		// try parse the current directive inside the location block
		std::size_t direLine = lineCount;
		std::string_view direName = ConfigHelpers::getDirectiveName(s, index);
		ConfigDirective dire = ConfigHelpers::getDirectiveFromName(direName);
		if (dire == ConfigDirective::UNKNOWN)
			configError(direLine, "unknown directive '" + std::string(direName) + "'");
		// there are no block directives inside location
		if (ConfigHelpers::getDirectiveType(direName, ConfigDirectiveLevel::LOCATION) != ConfigDirectiveType::SIMPLE)
			configError(direLine, "'" + std::string(direName) + "' is not allowed in a location block");

		// tries to get the arguments from whatever simple directive we found
		auto [ok, args] = ConfigHelpers::getSimpleDirectiveArgs(s, index, lineCount);
		if (!ok) configError(direLine, "missing ';' after '" + std::string(direName) + "'");
		// try to apply the directive to the location config
		// also takes care of further validation and throws errors where needed etc
		applyLocationDirective(location, dire, direName, args, direLine, seen);
	}
	// return the fully parsed location config yay
	return location;
}

// Checks the arguments of a server level directive and stores them in the server config
void WebservConfig::applyServerDirective(ServerConfig& server, ConfigDirective dire, std::string_view name,
			const std::vector<std::string_view>& args, std::size_t line, std::set<ConfigDirective>& seen) {
	// go through all directives that can be part of server block
	// all of these kind of do similar stuff:
	// - check argument count for that directive
	// - validate the arguments
	// - set/add whatever needs to be set/added for that specific directive
	switch (dire) {
		case ConfigDirective::LISTEN: {
			expectArgCount(name, args, line, 1, 1);
			std::optional<ListenAddress> address = ConfigHelpers::parseListen(args[0]);
			if (!address) configError(line, "invalid listen address '" + std::string(args[0])
				+ "' (expected port or host:port, port between 1 and 65535)");
			for (const ListenAddress& existing : server.Listens)
				if (existing.Host == address->Host && existing.Port == address->Port)
					configError(line, "duplicate listen address '" + std::string(args[0]) + "'");
			server.Listens.push_back(*address);
			break;
		}
		case ConfigDirective::ERROR_PAGE: {
			expectArgCount(name, args, line, 2, SIZE_MAX);
			std::string_view page = args.back();
			if (!page.starts_with('/')) configError(line, "error page '" + std::string(page) + "' must start with '/'");
			for (std::size_t i = 0; i + 1 < args.size(); i++) {
				auto code = WSConvert::TryParseNum<int>(args[i]);
				if (!code || *code < 300 || *code > 599)
					configError(line, "invalid error code '" + std::string(args[i]) + "' (expected 300 to 599)");
				server.ErrorPages[*code] = page;
			}
			break;
		}
		case ConfigDirective::CLIENT_MAX_BODY_SIZE: {
			expectOnce(name, dire, seen, line);
			expectArgCount(name, args, line, 1, 1);
			std::optional<std::size_t> size = ConfigHelpers::parseSize(args[0]);
			if (!size) configError(line, "invalid size '" + std::string(args[0]) + "' (expected a number, optionally ending in k, m or g)");
			server.ClientMaxBodySize = *size;
			break;
		}
		case ConfigDirective::ROOT:
			expectOnce(name, dire, seen, line);
			expectArgCount(name, args, line, 1, 1);
			server.Root = args[0];
			break;
		case ConfigDirective::INDEX:
			expectOnce(name, dire, seen, line);
			expectArgCount(name, args, line, 1, 1);
			server.Index = args[0];
			break;
		case ConfigDirective::AUTOINDEX: {
			expectOnce(name, dire, seen, line);
			expectArgCount(name, args, line, 1, 1);
			std::optional<bool> onOff = ConfigHelpers::parseOnOff(args[0]);
			if (!onOff) configError(line, "'autoindex' expects 'on' or 'off', got '" + std::string(args[0]) + "'");
			server.Autoindex = *onOff;
			break;
		}
		default:
			configError(line, "'" + std::string(name) + "' is not allowed in a server block");
	}
}

// Checks the arguments of a location level directive and stores them in the location config
// Same exact idea as the above applyServerDirective
void WebservConfig::applyLocationDirective(LocationConfig& location, ConfigDirective dire, std::string_view name,
			const std::vector<std::string_view>& args, std::size_t line, std::set<ConfigDirective>& seen) {
	switch (dire) {
		case ConfigDirective::ROOT:
			expectOnce(name, dire, seen, line);
			expectArgCount(name, args, line, 1, 1);
			location.Root = std::string(args[0]);
			break;
		case ConfigDirective::INDEX:
			expectOnce(name, dire, seen, line);
			expectArgCount(name, args, line, 1, 1);
			location.Index = std::string(args[0]);
			break;
		case ConfigDirective::AUTOINDEX: {
			expectOnce(name, dire, seen, line);
			expectArgCount(name, args, line, 1, 1);
			std::optional<bool> onOff = ConfigHelpers::parseOnOff(args[0]);
			if (!onOff) configError(line, "'autoindex' expects 'on' or 'off', got '" + std::string(args[0]) + "'");
			location.Autoindex = *onOff;
			break;
		}
		case ConfigDirective::CLIENT_MAX_BODY_SIZE: {
			expectOnce(name, dire, seen, line);
			expectArgCount(name, args, line, 1, 1);
			std::optional<std::size_t> size = ConfigHelpers::parseSize(args[0]);
			if (!size) configError(line, "invalid size '" + std::string(args[0]) + "' (expected a number, optionally ending in k, m or g)");
			location.ClientMaxBodySize = *size;
			break;
		}
		case ConfigDirective::ALLOW_METHODS:
			expectOnce(name, dire, seen, line);
			expectArgCount(name, args, line, 1, SIZE_MAX);
			for (std::string_view method : args) {
				if (!ConfigHelpers::isValidMethod(method))
					configError(line, "unknown method '" + std::string(method) + "' (expected GET, HEAD, POST or DELETE)");
				location.AllowedMethods.emplace(method);
			}
			break;
		case ConfigDirective::RETURN: {
			expectOnce(name, dire, seen, line);
			expectArgCount(name, args, line, 2, 2);
			auto code = WSConvert::TryParseNum<int>(args[0]);
			if (!code || (*code != 301 && *code != 302 && *code != 303 && *code != 307 && *code != 308))
				configError(line, "invalid redirect code '" + std::string(args[0]) + "' (expected 301, 302, 303, 307 or 308)");
			location.Redirect = std::make_pair(*code, std::string(args[1]));
			break;
		}
		case ConfigDirective::UPLOAD_STORE:
			expectOnce(name, dire, seen, line);
			expectArgCount(name, args, line, 1, 1);
			location.UploadStore = std::string(args[0]);
			break;
		case ConfigDirective::CGI: {
			expectArgCount(name, args, line, 2, 2);
			std::string_view extension = args[0];
			if (extension.size() < 2 || !extension.starts_with('.'))
				configError(line, "cgi extension '" + std::string(extension) + "' must, for example, look like '.py'");
			if (!location.CgiHandlers.try_emplace(std::string(extension), args[1]).second)
				configError(line, "duplicate cgi handler for '" + std::string(extension) + "'");
			break;
		}
		default:
			configError(line, "'" + std::string(name) + "' is not allowed in a location block");
	}
}

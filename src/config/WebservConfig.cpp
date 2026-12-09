#include "config/WebservConfig.hpp"
#include "config/ConfigHelpers.hpp"
#include <fstream>
#include <sstream>
#include <iostream>

WebservConfig::WebservConfig(const std::string& path) {
	parseConfigFile(path);
}

// Reads file to string, returns success as well
std::tuple<bool, std::string> WebservConfig::readFileToString(const std::string& path) {
	std::ifstream file(path, std::ios::binary);
	if (!file.is_open())
		return {false, ""};

	std::ostringstream contents;
	contents << file.rdbuf();

	if (file.bad())
		return {false, ""};

	return {true, contents.str()};
}

bool WebservConfig::parseConfigFile(const std::string& path) {
	auto [ok, content] = readFileToString(path);
	if (!ok) return false;

	std::size_t index = 0;
	std::size_t lineCount = 1;

	if (ConfigHelpers::findDirectiveStart(content, index, lineCount)) {
		std::string_view direName = ConfigHelpers::getDirectiveName(content, index);
		ConfigDirective dire = ConfigHelpers::getDirectiveFromName(direName);
		if (dire == ConfigDirective::UNKNOWN) return false;
		ConfigDirectiveType direType = ConfigHelpers::getDirectiveType(direName, ConfigDirectiveLevel::TOPLEVEL);
	}
	else std::cout << "Found non-directive character at line " << lineCount << ", index " << index << " (" << content[index] << ")\r\n";
	//TODO: actually remove, and ideally return a reason for failure to parse
	return true;
}
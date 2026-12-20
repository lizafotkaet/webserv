#pragma once

#include <string>
#include "config/ServerConfig.hpp"

class WebservConfig {
	public:
	explicit WebservConfig(const std::string& path);
	std::vector<ServerConfig> Configs;
	//TODO: Consider if these MAX_ definitions should be customizeable
	const static std::size_t MAX_HTTP_TARGET_SIZE = 8192;
	const static std::size_t MAX_HTTP_BODY_SIZE = 500 * 1024 *1024;
	const static std::size_t MAX_HTTP_HEADER_VALUE_SIZE = 1024;
	const static std::size_t MAX_HTTP_HEADER_NAME_SIZE = 1024;
	private:
	std::tuple<bool, std::string> readFileToString(const std::string& path);
	bool parseConfigFile(const std::string& path);
};
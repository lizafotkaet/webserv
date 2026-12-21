#pragma once

#include <string>
#include <string_view>
#include <vector>
#include <set>
#include "config/ServerConfig.hpp"
#include "config/ConfigDirective.hpp"

class WebservConfig {
	public:
	explicit WebservConfig(const std::string& path);
	std::vector<ServerConfig> Configs;
	//TODO: Consider if these MAX_ definitions should be customizeable
	const static std::size_t MAX_HTTP_TARGET_SIZE = 8192;
	const static std::size_t MAX_HTTP_BODY_SIZE = 500 * 1024 *1024;
	const static std::size_t MAX_HTTP_HEADER_VALUE_SIZE = 1024;
	const static std::size_t MAX_HTTP_HEADER_NAME_SIZE = 1024;
	const static std::size_t DEFAULT_CLIENT_MAX_BODY_SIZE = 1024 * 1024;
	private:
	void parseConfigFile(const std::string& path);
	ServerConfig parseServerBlock(std::string_view s, std::size_t &lineCount);
	LocationConfig parseLocationBlock(std::string_view path, std::string_view s, std::size_t &lineCount);
	void applyServerDirective(ServerConfig& server, ConfigDirective dire, std::string_view name,
			const std::vector<std::string_view>& args, std::size_t line, std::set<ConfigDirective>& seen);
	void applyLocationDirective(LocationConfig& location, ConfigDirective dire, std::string_view name,
			const std::vector<std::string_view>& args, std::size_t line, std::set<ConfigDirective>& seen);
};

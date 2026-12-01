#pragma once

#include <string>

class WebservConfig {
	public:
	explicit WebservConfig(const std::string& path);
	//TODO: Consider if these MAX_ definitions should be customizeable
	const static std::size_t MAX_HTTP_TARGET_SIZE = 8192;
	const static std::size_t MAX_HTTP_BODY_SIZE = 10485760;
	const static std::size_t MAX_HTTP_HEADER_VALUE_SIZE = 1024;
	const static std::size_t MAX_HTTP_HEADER_NAME_SIZE = 1024;
};
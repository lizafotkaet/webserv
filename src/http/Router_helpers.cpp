#include "http/Router.hpp"

#include <sys/stat.h>
#include <unistd.h>
#include <vector>

std::string methodToString(HttpMethod m)
{
	switch (m) {
		case HttpMethod::GET:    return "GET";
		case HttpMethod::POST:   return "POST";
		case HttpMethod::HEAD:   return "HEAD";
		case HttpMethod::DELETE: return "DELETE";
		default:                 return "";
	}
}

int hexValue(char c)
{
	if (c >= '0' && c <= '9') return c - '0';
	if (c >= 'a' && c <= 'f') return c - 'a' + 10;
	if (c >= 'A' && c <= 'F') return c - 'A' + 10;
	return -1;
}


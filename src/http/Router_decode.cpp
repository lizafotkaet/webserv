#include "http/Router.hpp"

#include <sys/stat.h>
#include <unistd.h>
#include <vector>

// "/my%20file.txt" -> "/my file.txt". Returns false on broken escapes or "%00".
bool percentDecode(const std::string& in, std::string& out)
{
	out.clear();
	for (size_t i = 0; i < in.size(); i++) {
		if (in[i] != '%') {
			out += in[i];
			continue;
		}
		if (i + 2 >= in.size())
			return false;
		int hi = hexValue(in[i + 1]);
		int lo = hexValue(in[i + 2]);
		if (hi < 0 || lo < 0 || (hi == 0 && lo == 0))
			return false;
		out += static_cast<char>(hi * 16 + lo);
		i += 2;
	}
	return true;
}

// Resolves "//", "." and ".." so nobody can escape the root with "/../../etc/passwd".
// Keeps a trailing '/' because it matters for directories.
// Returns false if ".." would go above "/".
bool normalizePath(const std::string& in, std::string& out)
{
	if (in.empty() || in[0] != '/')
		return false;

	std::vector<std::string> parts;
	size_t i = 0;
	while (i < in.size()) {
		size_t next = in.find('/', i);
		if (next == std::string::npos)
			next = in.size();
		std::string segment = in.substr(i, next - i);
		if (segment == "..") {
			if (parts.empty())
				return false;
			parts.pop_back();
		}
		else if (!segment.empty() && segment != ".")
			parts.push_back(segment);
		i = next + 1;
	}

	out = "/";
	for (size_t p = 0; p < parts.size(); p++) {
		out += parts[p];
		if (p + 1 < parts.size())
			out += "/";
	}
	bool endsLikeDir = in.back() == '/' || in.ends_with("/.") || in.ends_with("/..");
	if (!parts.empty() && endsLikeDir)
		out += "/";
	return true;
}

// "/upload/" -> "/upload", but "/" stays "/"
std::string stripTrailingSlash(std::string s)
{
	while (s.size() > 1 && s.back() == '/')
		s.pop_back();
	return s;
}
#include <cctype>
#include "helpers/MultipartHelpers.hpp"
#include "helpers/GeneralHelpers.hpp"

std::optional<std::string> MultipartHelpers::ExtractBoundary(std::string_view contentType)
{
	// This header value is apparently not case sensitive
	std::string lower = GeneralHelpers::ToLower(contentType);
	// Leave if the content type isn't multipart
	if (!lower.starts_with("multipart/form-data"))
		return std::nullopt;
	// Find the boundary start
	std::size_t pos = lower.find("boundary=");
	// Skip anything that looks like the "boundary=" string we need, but isn't actually (like "uhhboundary=")
	while (pos != std::string::npos && pos > 0 && lower[pos - 1] != ';' && lower[pos - 1] != ' ' && lower[pos - 1] != '\t')
		pos = lower.find("boundary=", pos + 1);
	// Leave if no real boundary= was found
	if (pos == std::string::npos)
		return std::nullopt;
	pos += 9;
	std::string boundary;
	// Get rid of surrounding quotes
	if (pos < contentType.size() && contentType[pos] == '"') {
		std::size_t end = contentType.find('"', pos + 1);
		// Leave if no closing quote
		if (end == std::string_view::npos)
			return std::nullopt;
		boundary = contentType.substr(pos + 1, end - pos - 1);
	}
	else {
		// If a semicolon follows, the boundary value ends there
		std::size_t end = contentType.find(';', pos);
		// Grab value until ; or until the end if there is no ;
		std::string_view value = contentType.substr(pos, end == std::string_view::npos ? std::string_view::npos : end - pos);
		// Get rid of trailing whitespace
		while (!value.empty() && (value.back() == ' ' || value.back() == '\t'))
			value.remove_suffix(1);
		boundary = value;
	}
	// If the final boundary value is empty or bigger than the max allowed boundary size, leave
	if (boundary.empty() || boundary.size() > 70)
		return std::nullopt;
	// yay!
	return boundary;
}

std::optional<std::string> MultipartHelpers::extractFileName(std::string_view partHeaders)
{
	std::size_t lineStart = 0;
	while (lineStart <= partHeaders.size()) {
		// Determine where this header line ends
		std::size_t lineEnd = partHeaders.find("\r\n", lineStart);
		if (lineEnd == std::string_view::npos)
			lineEnd = partHeaders.size();
		// Take only the one line
		std::string_view line = partHeaders.substr(lineStart, lineEnd - lineStart);
		lineStart = lineEnd + 2;
		// Find the colon separating header name/value
		std::size_t colon = line.find(':');
		// If no colon is found or it's not the header that holds filename, continue to the next header line
		if (colon == std::string_view::npos || GeneralHelpers::ToLower(line.substr(0, colon)) != "content-disposition")
			continue;
		std::string value(line.substr(colon + 1));
		std::string lower = GeneralHelpers::ToLower(value);
		std::size_t pos = lower.find("filename=");
		// Find a "real" filename, not one that looks like it
		// This works the same as with boundary in the function above
		while (pos != std::string::npos && pos > 0 && lower[pos - 1] != ';' && lower[pos - 1] != ' ' && lower[pos - 1] != '\t')
			pos = lower.find("filename=", pos + 1);
		if (pos == std::string::npos)
			return std::nullopt;
		pos += 9;
		std::string name;
		// Check if filename is surrounded by quotes
		if (pos < value.size() && value[pos] == '"') {
			for (std::size_t i = pos + 1; i < value.size(); ++i) {
				// If current character is backslash, it's trying to escape the next character
				// so we will add the next character literally and skip the backslash
				if (value[i] == '\\' && i + 1 < value.size())
					name += value[++i];
				// If current char is another quote, we've reached the end of filename and can return it
				else if (value[i] == '"')
					return name;
				else
					name += value[i];
			}
			// No closing quote found, leave
			return std::nullopt;
		}
		// Without quotes, this works the same as the function above for boundaries
		// Find (or dont find) a semicolon to end the value and decide where the name ends based on that
		std::size_t end = value.find(';', pos);
		name = value.substr(pos, end == std::string::npos ? std::string::npos : end - pos);
		// Get rid of trailing whitespace here too
		while (!name.empty() && (name.back() == ' ' || name.back() == '\t'))
			name.pop_back();
		return name;
	}
	return std::nullopt;
}

std::optional<std::vector<MultipartFile>> MultipartHelpers::ParseFiles(std::string_view body, std::string_view boundary)
{
	std::string delimiter = "--" + std::string(boundary);
	std::string nextDelimiter = "\r\n" + delimiter;
	std::vector<MultipartFile> files;

	// Find first delimiter, this also skips whatever comes before the first one, which is fine
	std::size_t pos = body.find(delimiter);

	// If no delimiter is found at all or the first one is prefixed with a newline, we've found no files
	if (pos == std::string_view::npos || (pos != 0 && body.find(nextDelimiter) != pos - 2))
		return std::nullopt;
	pos += delimiter.size();

	while (true) {
		// If delimiter is followed by "--" it marks the end of the files in this req
		if (body.substr(pos, 2) == "--")
			return files;
		// If delimiter is not followed by a CRLF, the delimiter is invalid and we leave
		if (body.substr(pos, 2) != "\r\n")
			return std::nullopt;
		pos += 2;

		std::size_t contentStart;
		std::string_view headers;
		// Check if the previous CRLF is followed directly by another
		// which would indicate we have no headers for this piece
		if (body.substr(pos, 2) == "\r\n") {
			contentStart = pos + 2;
		}
		else {
			// We calculate the size of the headers for this piece and set a headers sv
			std::size_t headersEnd = body.find("\r\n\r\n", pos);
			if (headersEnd == std::string_view::npos)
				return std::nullopt;
			headers = body.substr(pos, headersEnd - pos);
			// content starts after the double CRLF
			contentStart = headersEnd + 4;
		}

		// Find the next delimiter so we can calc where the content of this piece ends
		std::size_t contentEnd = body.find(nextDelimiter, contentStart);
		// If there is no end marked, we leave
		if (contentEnd == std::string_view::npos)
			return std::nullopt;

		std::optional<std::string> fileName = extractFileName(headers);
		// If a filename was found and is not empty, store a new file struct in our list
		if (fileName && !fileName->empty())
			files.push_back({ *fileName, std::string(body.substr(contentStart, contentEnd - contentStart)) });
		// For the next iteration, set position to the next piece
		// (header start or content start if no headers are present)
		pos = contentEnd + nextDelimiter.size();
	}
}

std::optional<std::string> MultipartHelpers::SanitizeFileName(std::string_view name)
{
	std::size_t lastSep = name.find_last_of("/\\");
	// If file name contains a slash, this name could escape the current directory so we don't accept it
	if (lastSep != std::string_view::npos)
		name = name.substr(lastSep + 1);


	std::string safe;
	// Only append allowed, safe characters to the safe string
	for (char c : name) {
		unsigned char uc = static_cast<unsigned char>(c);
		if (std::isalnum(uc) || c == '.' || c == '-' || c == '_')
			safe += c;
		else
			safe += '_';
	}
	// Strip extra dots from the start of the filename
	while (!safe.empty() && safe.front() == '.')
		safe.erase(0, 1);
	// Strip anything that is longer than 200 characters
	if (safe.size() > 200)
		safe.erase(0, safe.size() - 200);
	// Return nothing if the filename is empty
	if (safe.empty())
		return std::nullopt;
	return safe;
}

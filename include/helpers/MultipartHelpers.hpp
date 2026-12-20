#pragma once
#include <optional>
#include <string>
#include <string_view>
#include <vector>

// Holds multipart file data, as you can probably tell
struct MultipartFile {
	std::string FileName;
	std::string Content;
};

class MultipartHelpers {
	public:
	// Extracts the value of "boundary" in the Content-Type header
	// Returns nullopt if it's not found or invalid
	// The boundary is used to separate data/files
	static std::optional<std::string> ExtractBoundary(std::string_view contentType);
	// Returns a list of all the files found in a multipart request
	static std::optional<std::vector<MultipartFile>> ParseFiles(std::string_view body, std::string_view boundary);
	// Cleans up anything unsafe in a filename given by a multipart request
	static std::optional<std::string> SanitizeFileName(std::string_view name);
	private:
	// Extracts the intended filename of a file upload
	static std::optional<std::string> extractFileName(std::string_view partHeaders);
};

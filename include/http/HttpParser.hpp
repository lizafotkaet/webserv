#pragma once
#include <string>
#include "http/HttpParserState.hpp"
#include "http/HttpParserResultState.hpp"
#include "http/HttpParserBodyType.hpp"
#include "http/HttpStatusCode.hpp"
#include "HttpRequest.hpp"

class HttpParser {
	public:
	// We append all the received buffers to this string so it becomes whole
	std::string buffer;
	// The state of parsing we're in, used to keep track of what is next
	HttpParserState state;
	// The state of the result from parsing, used to keep track if whether we need to continue parsing
	HttpParserResultState resultState;
	// The resulting HttpRequest class, will be filled with everything we parse
	HttpRequest result;
	// The HTTP status code that matches the resultState
	HttpStatusCode parsingStatusCode;

	static bool IsUnrepeatableHeader(const std::string &headerName);

	// Used by the core loop to add received bytes onto the request string
	HttpParser();
	void AppendBytes(std::string_view);
	void ResumeBody(std::size_t configuredLimit);
	private:
	static bool isValidHttpTargetChar(char c);
	static bool isValidHttpTarget(std::string_view sv);
	static bool isTchar(unsigned char c);
	static bool isFieldValueChar(unsigned char c);
	static bool isValidHeaderName(const std::string &s);
	static bool isValidHeaderValue(const std::string &s);
	static bool isRecognizedHeader(const std::string &headerName);
	inline static const std::string HTTP_PATH_SPECIAL_CHARS = "-_.~/!$&'()*+,;=:@%?";
	HttpParserBodyType bodyType;
	// bool contentLengthSet;
	std::size_t contentLength;
	std::size_t bodyLimit = 0;
	void tryContinueParsing();
	void parseMethod();
	void parsePath();
	void parseHttpVersion();
	void parseHeader();
	void parseChunkedBody();
	void parseNormalBody();
	void parseBody();
	void setBodyType();
};
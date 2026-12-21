#include "http/HttpResponse.hpp"
#include "helpers/GeneralHelpers.hpp"

// Builds only the status line and headers, ending with the empty line. The body is sent separately,
// so it never has to be copied into one big string together with the headers
std::string HttpResponse::SerializeHead() const {
	std::size_t contentLength = Body.size();
	std::string resp = "HTTP/1.0 "; // starting string with http version
	
	// add status code (number)
	resp += std::to_string(static_cast<int>(StatusCode));
	// add status code (reason/text)
	resp += " " + std::string(GeneralHelpers::HttpStatusReason(StatusCode)) + "\r\n";
	// go through all headers and add them to response string
	// skips connection and content-length because we decide on those ourselves
	for (const auto& [name, value] : Headers) {
		if (name == "connection" || name == "content-length") continue;
		resp += name + ": " + value + "\r\n";
	}
	// Add calculated content-length, CGI could be lying/wrong about theirs so we do it
	if (StatusCode != HttpStatusCode::NO_CONTENT)
		resp += "content-length: " + std::to_string(contentLength) + "\r\n";
	// We don't support keep-alive, so we always add close
	resp += "connection: close\r\n";
	// End headers with CRLF
	resp += "\r\n";
	return resp;
}

// Whether the body goes out after the headers: not for a HEAD request, and never for a 204
bool HttpResponse::SendsBody(bool headOnly) const {
	return !headOnly && StatusCode != HttpStatusCode::NO_CONTENT;
}

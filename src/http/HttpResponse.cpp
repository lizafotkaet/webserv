#include "http/HttpResponse.hpp"
#include "helpers/GeneralHelpers.hpp"

std::string HttpResponse::Serialize(bool headOnly) const {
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

	// Add body only if it wasn't a HEAD request (or 204)
	if (!headOnly && StatusCode != HttpStatusCode::NO_CONTENT) resp += Body;
	return resp;
}
#pragma once

#include "http/HttpRequest.hpp"
#include "http/HttpStatusCode.hpp"

class HttpResponse {
	public:
	HttpStatusCode StatusCode = HttpStatusCode::BAD_REQUEST;
	std::map<std::string, std::string> Headers;
	std::string Body;
	std::string Serialize(bool headOnly) const;
	std::string SerializeHead() const;
	bool SendsBody(bool headOnly) const;
};
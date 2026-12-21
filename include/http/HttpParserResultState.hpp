#pragma once

enum class HttpParserResultState {
	UNFINISHED,
	HEADERS_COMPLETE,
	VALID,
	INVALID
};
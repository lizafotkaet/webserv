#pragma once

#include "../includes.h"


class Cgi{
	public :
	// define both laterrrr
		Cgi(const RouteResult& route, const HttpRequest& request, const ServerConfig& server);
		~Cgi();                                   // kill + waitpid if still running, close fds
		Cgi(const Cgi&) = delete;
		Cgi& operator=(const Cgi&) = delete;

	

	private :

	

};
#pragma once

#include "includes.hpp"
#include "cgi/Cgi.hpp"


class Client
{
	public:
		enum State
		{
			READING,  // waiting for (more of) the request
			CGI_RUNNING, // waiting for a cgi script output
			WRITING,  // sending the response
			DONE      // response fully sent, connection can be closed
		};

		Client(int fd, const std::vector<const ServerConfig*>& configs);
		Client(const Client&) = delete;
		Client& operator=(const Client&) = delete;

		int                     getFd() const;
		State                   getState() const;
		time_t                  getLastActivity() const;
		const ServerConfig&     getConfig() const;
		std::optional<Cgi>&		getCgi();

		// Called by the Server when epoll says the fd is ready.
		// Each does exactly ONE recv()/send(). Return false if the client must be dropped.
		bool                    onReadable();
		bool                    onWritable();

		// Used for timeouts / errors: replace whatever we were doing with this response
		void                    setResponse(HttpResponse response, bool headOnly);

		// Client went quiet mid-request: queue a 408 (goes through the error_page logic)
		void                    onTimeout();

		// Give up on the script: kill it and queue this error (504 = too slow, 500 = our fault).
		// Same rule as finishCgi(): stopCgiWatch() first
		void                    abortCgi(HttpStatusCode code);

		// The script is done: turn its output into our response.
		// The Server must take the pipes out of epoll BEFORE this (stopCgiWatch), because it closes them
		void                    finishCgi();

	private:
		int                                 m_Fd;
		std::uint16_t                       m_LocalPort; // port this connection came in on (for CGI SERVER_PORT)
		std::vector<const ServerConfig*>    m_Configs;   // server blocks for the socket that accepted us
		State                               m_State;
		time_t                              m_LastActivity;
		HttpParser							m_Parser;
		std::optional<Cgi> 					m_Cgi;
		int									m_InternalRedirects;
		std::string                         m_WriteHead;    // status line + headers
		std::string                         m_WriteBody;    // sent right after the head, never copied into it
		size_t                              m_BytesSent;

		void                                handleRequest();
		void                                runRequest(HttpRequest& request);
		// void								buildResponse();
};

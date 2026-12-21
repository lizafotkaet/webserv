#pragma once

#include <chrono>
#include <string>
#include <vector>
#include <sys/types.h>
#include <optional>
#include <cstdint>

#include "config/ServerConfig.hpp"
#include "http/HttpRequest.hpp"
#include "http/HttpResponse.hpp"
#include "http/Router.hpp"
#include "cgi/CgiResponseType.hpp"

// One running CGI script. It owns the child process and our two pipe ends.
// It knows nothing about epoll: the Server watches the fds and calls writeBody()/readOutput().
//
//   request body --> [m_StdinFd  ==pipe==> script's stdin ]
//   m_Output     <-- [m_StdoutFd <==pipe== script's stdout]
class Cgi {
	public :
		// Starts the script. Throws std::runtime_error if pipe/fork/fcntl fails.
		// localPort: the port the client connected to (0 = unknown, fall back to the config)
		Cgi(const RouteResult& route, HttpRequest& request, const ServerConfig& server, std::uint16_t localPort);
		~Cgi();                                   // kill + waitpid if still running, close fds
		Cgi(const Cgi&) = delete;
		Cgi& operator=(const Cgi&) = delete;

		int				getStdinFd() const;       // -1 if closed (or if there was no body to send)
		int				getStdoutFd() const;      // -1 if closed
		bool			timedOut() const;

		// Call when epoll says the fd is ready. Each does exactly ONE write()/read().
		// false = finished with this pipe: remove it from epoll, THEN call closeStdin()/closeStdout()
		bool			writeBody();
		bool			readOutput();

		void			closeStdin();
		void			closeStdout();

		// Complete once readOutput() returned false. Pass it to HttpResponseBuilder::BuildCgi()
		std::string&	getOutput();
		static CgiResponseType GetCgiResponseType(bool hasLoc, bool hasCT, int status);
		

	private :
		const ServerConfig&	m_Server;
		pid_t				m_Pid;
		int					m_StdinFd;            // we write the request body here
		int					m_StdoutFd;           // we read the script's output here
		using Clock = std::chrono::steady_clock;
		const Clock::time_point m_Started = Clock::now();
		Clock::time_point m_LastActivity = m_Started;
		std::string			m_Body;
		size_t				m_BodySent;
		std::string			m_Output;

		void				start(const RouteResult& route, const HttpRequest& request, std::uint16_t localPort);

		static std::vector<std::string>	buildEnv(const RouteResult& route, const HttpRequest& request,
										         const ServerConfig& server, std::uint16_t localPort);
};

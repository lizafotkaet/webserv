#pragma once

#include "includes.hpp"
#include "Client.hpp"
#include <csignal>

// O_NONBLOCK + FD_CLOEXEC, throws on failure. Used for sockets and for our CGI pipe ends
void setNonBlocking(int fd);

class Server{
	public :

		explicit Server(const std::vector<ServerConfig>& configs); // explicit cause 1 arg, making servers eggspensive
		~Server();
		Server(const Server&) = delete;
		Server& operator=(const Server&) = delete;
		void run(const volatile std::sig_atomic_t& stopRequested);
		void stop();
	
	private : 
		const std::vector<ServerConfig>&                     m_Configs;
		int                                                  m_EpollFd;
		bool                                                 m_Running;

		// listening fd -> server blocks that listen on that host:port
		std::map<int, std::vector<const ServerConfig*>>      m_Listeners;
		// client fd -> client
		std::map<int, Client>               				m_Clients;
		// cgi pipes fd's
		std::map<int, int>									m_CgiFds;
		// sockets whose response is sent: still reading (and discarding) what the client sends
		// so closing them doesn't reset the connection before the client reads the response
		std::map<int, time_t>								m_Draining;


		void    setupListeners();
		int     createListenSocket(const ListenAddress& addr);
		void    acceptClient(int listenFd);
		void    handleClientEvent(int fd, uint32_t events);
		void    closeClient(int fd);
		void    startDraining(int fd);
		void    handleDrainEvent(int fd, uint32_t events);
		void    closeDraining(int fd);
		void    checkTimeouts();

		void	handleCgiEvent(int pipeFd, uint32_t events);
		void	startCgiWatch(int clientFd, Client& client);
		void	stopCgiWatch(Client& client);

		void    epollAdd(int fd, uint32_t events);
		void    epollMod(int fd, uint32_t events);
};

#include "server/Server.hpp"

// ---------- da EVENT LOOOOOOP ----------

void Server::run(const volatile std::sig_atomic_t& stopRequested)
{
	struct epoll_event events[MAX_EVENTS];
	m_Running = true;

	while (m_Running && !stopRequested)
	{
		int n = epoll_wait(m_EpollFd, events, MAX_EVENTS, 1000);

		for (int i = 0; i < n && !stopRequested; ++i)
		{
			int fd = events[i].data.fd;
			try {
				if (m_Listeners.count(fd)){
					acceptClient(fd);
				}
				else if (m_CgiFds.count(fd)){
					handleCgiEvent(fd, events[i].events);
				}
				else if (m_Draining.count(fd)){
					handleDrainEvent(fd, events[i].events);
				}
				else
					handleClientEvent(fd, events[i].events);
			} catch (const std::exception& e){
				std::cerr << "Bad client((: " << e.what() << '\n';
				auto it = m_CgiFds.find(fd);
				int clientFd = (it != m_CgiFds.end()) ? it->second : fd;
				if (m_Clients.count(clientFd))
					closeClient(clientFd);
				else if (m_Draining.count(fd))
					closeDraining(fd);
			}
		}
		if (!stopRequested)
			checkTimeouts();
	}
	std::cout << "\nServer stopped." << std::endl;
}

void Server::stop()
{
	m_Running = false;
}

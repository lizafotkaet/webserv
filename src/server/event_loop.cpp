#include "server/Server.h"

// ---------- da EVENT LOOOOOOP ----------

void Server::run()
{
	struct epoll_event events[MAX_EVENTS];
	m_Running = true;

	while (m_Running)
	{
		// 1s timeout so checkTimeouts() runs even when nothing happens
		int n = epoll_wait(m_EpollFd, events, MAX_EVENTS, 1000);

		for (int i = 0; i < n; ++i)
		{
			int fd = events[i].data.fd;
			if (m_Listeners.count(fd)){
				acceptClient(fd);
			}
			// else if (m_CgiFds.count(fd)){
			// 	handleCgiEvent(fd, events[i].events);
			// }
			else
				handleClientEvent(fd, events[i].events);
		}
		checkTimeouts();
	}
	std::cout << "\nServer stopped." << std::endl;
}

void Server::stop()
{
	m_Running = false;
}

#include "server/Server.hpp"

// for both 408 request/ 504 gateway timeout

void Server::checkTimeouts()
{
	time_t now = std::time(nullptr);
	std::vector<int> toClose;

	for (auto& [fd, client] : m_Clients)
	{
		try{
			switch (client.getState())
			{
				case Client::READING:
					// Client too slow sending the request: 408, close once it's sent
					if (now - client.getLastActivity() >= CLIENT_TIMEOUT)
					{
						client.onTimeout();
						epollMod(fd, EPOLLOUT);
					}
					break;

				case Client::CGI_RUNNING:
					if (client.getCgi() && client.getCgi()->timedOut())
					{
						stopCgiWatch(client);
						client.abortCgi(HttpStatusCode::GATEWAY_TIMEOUT);
						epollMod(fd, EPOLLOUT);
					}
					break;

				case Client::WRITING:
					// Client stopped reading our response: nobody to answer, just drop it
					if (now - client.getLastActivity() >= CLIENT_TIMEOUT)
						toClose.push_back(fd);
					break;

				case Client::DONE:
					break;
			}
		} catch (const std::exception& e) {
			// couldn't switch it to writing: the 408/504 can never be sent, so drop it
			std::cerr << "timeout handling failed: " << e.what() << '\n';
			toClose.push_back(fd);
		}
	}
	for (int fd : toClose)
		closeClient(fd);

	std::vector<int> drained;
	for (auto& [fd, since] : m_Draining)
		if (now - since >= DRAIN_TIMEOUT)
			drained.push_back(fd);
	for (int fd : drained)
		closeDraining(fd);
}


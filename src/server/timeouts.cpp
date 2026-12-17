#include "server/Server.h"

// for both 408 request/ 504 gateway timeout

void Server::checkTimeouts()
{
	time_t now = std::time(nullptr);
	std::vector<int> toClose;

	for (auto& [fd, client] : m_Clients)
	{
		switch (client->getState())
		{
			case Client::READING:
				// Client too slow sending the request: 408, close once it's sent
				if (now - client->getLastActivity() >= CLIENT_TIMEOUT)
				{
					client->onTimeout();
					epollMod(fd, EPOLLOUT);
				}
				break;

			case Client::CGI_RUNNING:
				// TODO: script too slow -> kill it, 504 (needs Cgi to store pid + start time)
				break;

			case Client::WRITING:
				// Client stopped reading our response: nobody to answer, just drop it
				if (now - client->getLastActivity() >= CLIENT_TIMEOUT)
					toClose.push_back(fd);
				break;

			case Client::DONE:
				break;
		}
	}
	for (int fd : toClose)
		closeClient(fd);
}


#include "../../include/server/Server.hpp"

void Server::startCgiWatch(int clientFd, Client& client)
{
	Cgi& cgi = *client.getCgi();
	epollMod(clientFd, 0);   // stop listening to the client while the script runs
	try {
		epollAdd(cgi.getStdoutFd(), EPOLLIN);
		m_CgiFds[cgi.getStdoutFd()] = clientFd;
		if (cgi.getStdinFd() != -1)   // -1 = no body to send
		{
			epollAdd(cgi.getStdinFd(), EPOLLOUT);
			m_CgiFds[cgi.getStdinFd()] = clientFd;
		}
	} catch (const std::exception&) {
		// We can't watch the script, so only this client gets a 500. The server keeps running
		stopCgiWatch(client);
		client.abortCgi(HttpStatusCode::INTERNAL_SERVER_ERROR);
		epollMod(clientFd, EPOLLOUT);
	}
}

void Server::stopCgiWatch(Client& client)
{
	if (!client.getCgi())
		return;
	for (int fd : { client.getCgi()->getStdinFd(), client.getCgi()->getStdoutFd() })
	{
		if (fd == -1)
			continue;
		epoll_ctl(m_EpollFd, EPOLL_CTL_DEL, fd, nullptr);
		m_CgiFds.erase(fd);
	}
}

void Server::handleCgiEvent(int pipeFd, uint32_t events)
{
	int clientFd = m_CgiFds.at(pipeFd);
	Client& client = m_Clients.at(clientFd);
	Cgi& cgi = *client.getCgi();

	if (pipeFd == cgi.getStdinFd())
	{
		if ((events & EPOLLERR) || !cgi.writeBody())
		{
			epoll_ctl(m_EpollFd, EPOLL_CTL_DEL, pipeFd, nullptr);
			m_CgiFds.erase(pipeFd);
			cgi.closeStdin();   // the script sees EOF
		}
	}
	else if (!cgi.readOutput())   // script is done
	{
		stopCgiWatch(client);
		client.finishCgi();
		if (client.getState() == Client::CGI_RUNNING)
			startCgiWatch(clientFd, client);
		else
			epollMod(clientFd, EPOLLOUT);
	}
}

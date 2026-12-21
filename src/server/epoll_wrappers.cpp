#include "server/Server.hpp"

void Server::epollAdd(int fd, uint32_t events)
{
	struct epoll_event ev;
	std::memset(&ev, 0, sizeof(ev));
	ev.events = events;
	ev.data.fd = fd;
	if (epoll_ctl(m_EpollFd, EPOLL_CTL_ADD, fd, &ev) == -1)
		throw std::runtime_error("epoll_ctl(ADD) failed");
}

void Server::epollMod(int fd, uint32_t events)
{
	struct epoll_event ev;
	std::memset(&ev, 0, sizeof(ev));
	ev.events = events;
	ev.data.fd = fd;
	if (epoll_ctl(m_EpollFd, EPOLL_CTL_MOD, fd, &ev) == -1){
		throw std::runtime_error("epoll_ctl(MOD) failed");
	}
}
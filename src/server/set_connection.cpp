#include "server/Server.hpp"

// ---------- construction ----------

Server::Server(const std::vector<ServerConfig>& configs)
	: m_Configs(configs), m_EpollFd(-1), m_Running(false)
{
	try{
		m_EpollFd = epoll_create(1);
		if (m_EpollFd == -1)
			throw std::runtime_error("epoll_create failed");
		if (fcntl(m_EpollFd, F_SETFD, FD_CLOEXEC) == -1)
			throw std::runtime_error("fcntl(FD_CLOEXEC) failed");
		setupListeners();
	} catch(std::exception& e){
		for (auto& [fd, configs] : m_Listeners)
			close(fd);
		if (m_EpollFd != -1)
			close(m_EpollFd);
		throw;
	}
}

Server::~Server()
{
	for (auto& [fd, client] : m_Clients)
		close(fd);
	for (auto& [fd, since] : m_Draining)
		close(fd);
	for (auto& [fd, configs] : m_Listeners)
		close(fd);
	if (m_EpollFd != -1)
		close(m_EpollFd);
}
// ---------- helpers ----------

void setNonBlocking(int fd)
{
	if (fcntl(fd, F_SETFL, O_NONBLOCK) == -1)
		throw std::runtime_error("fcntl(O_NONBLOCK) failed");
	// So the fd isn't inherited by CGI children after fork()/execve()
	if (fcntl(fd, F_SETFD, FD_CLOEXEC) == -1)
		throw std::runtime_error("fcntl(FD_CLOEXEC) failed");
}

static std::string addrKey(const ListenAddress& a)
{
	return a.Host + ":" + std::to_string(a.Port);
}


// One socket per UNIQUE host:port. Several server blocks may share it.
void Server::setupListeners()
{
	std::map<std::string, int> opened;   // "host:port" -> listening fd
	
	for (const ServerConfig& cfg : m_Configs)
	{
		for (const ListenAddress& addr : cfg.Listens)
		{
			std::string key = addrKey(addr);
			auto it = opened.find(key);
			if (it == opened.end())
			{
				int fd = createListenSocket(addr);
				opened[key] = fd;
				m_Listeners[fd].push_back(&cfg);
				std::cout << "Listening on http://" << key << std::endl;
			}
			else
			{
				// Same address used by another server block: share the socket,
				// but don't add the same block twice (e.g. a duplicated listen line)
				auto& list = m_Listeners[it->second];
				if (list.back() != &cfg)
					list.push_back(&cfg);
			}
		}
	}
	if (m_Listeners.empty())
		throw std::runtime_error("no listen addresses in config");
}

int Server::createListenSocket(const ListenAddress& addr)
{
	struct addrinfo hints;
	std::memset(&hints, 0, sizeof(hints));
	hints.ai_family = AF_INET;
	hints.ai_socktype = SOCK_STREAM;
	hints.ai_flags = AI_PASSIVE;

	struct addrinfo* res = nullptr;
	std::string port = std::to_string(addr.Port);
	if (getaddrinfo(addr.Host.c_str(), port.c_str(), &hints, &res) != 0)
		throw std::runtime_error("invalid listen address: " + addrKey(addr));

	int fd = socket(res->ai_family, res->ai_socktype, res->ai_protocol);
	if (fd == -1)
	{
		freeaddrinfo(res);
		throw std::runtime_error("socket() failed");
	}

	int yes = 1;
	setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));

	if (bind(fd, res->ai_addr, res->ai_addrlen) == -1)
	{
		freeaddrinfo(res);
		close(fd);
		throw std::runtime_error("bind() failed on " + addrKey(addr)
			+ " (port in use, or overlaps with a 0.0.0.0 listen?)");
	}
	freeaddrinfo(res);

	if (listen(fd, SOMAXCONN) == -1)
	{
		close(fd);
		throw std::runtime_error("listen() failed on " + addrKey(addr));
	}
	try {
		setNonBlocking(fd);
		epollAdd(fd, EPOLLIN);
	} catch (const std::exception& e) {
		close(fd);   // not in m_Listeners yet, so the constructor can't close it
		throw;
	}
	return fd;
}

void Server::acceptClient(int listenFd)
{
	int fd{accept(listenFd, nullptr, nullptr)};
	if (fd == -1)
		return;   // nothing to accept after all; don't check errno, just move on

	try {
		setNonBlocking(fd);
		epollAdd(fd, EPOLLIN);
	} catch (const std::exception&) {
		close(fd);
		return;
	}
	m_Clients.try_emplace(fd, fd, m_Listeners[listenFd]);
}

void Server::handleClientEvent(int fd, uint32_t events)
{
	auto it = m_Clients.find(fd);
	if (it == m_Clients.end())
		return ;   // already closed earlier in this batch of events
	Client& client{it->second};

	if (events & (EPOLLERR | EPOLLHUP))
		return closeClient(fd);

	if ((events & EPOLLIN) && client.getState() == Client::READING)
	{
		if (!client.onReadable())
			return closeClient(fd);
		if (client.getState() == Client::WRITING)
			epollMod(fd, EPOLLOUT);   // request complete: switch to writing
		else if (client.getState() == Client::CGI_RUNNING)
			startCgiWatch(fd, client);
	}
	else if ((events & EPOLLOUT) && client.getState() == Client::WRITING)
	{
		if (!client.onWritable())
			return closeClient(fd);
	}

	if (client.getState() == Client::DONE)
		startDraining(fd);
}

// "Lingering close": the response is fully sent, but the client may still be sending its body
// (e.g. we answered 413 early). Closing now with unread data makes the kernel send a reset,
// and the client may lose our response. So stop writing, discard input for a bit, then close.
void Server::startDraining(int fd)
{
	auto it = m_Clients.find(fd);
	if (it != m_Clients.end())
		stopCgiWatch(it->second);
	m_Clients.erase(fd);

	shutdown(fd, SHUT_WR);   // instead of close; this means the socket stays open for reading
	try {
		epollMod(fd, EPOLLIN);
	} catch (const std::exception&) {
		epoll_ctl(m_EpollFd, EPOLL_CTL_DEL, fd, nullptr);
		close(fd);
		return;
	}
	m_Draining[fd] = std::time(nullptr);
}

void Server::handleDrainEvent(int fd, uint32_t events)
{
	if (events & (EPOLLERR | EPOLLHUP))
		return closeDraining(fd);
	char buf[8192];
	if (read(fd, buf, sizeof(buf)) <= 0)   // client closed (or error): done
		closeDraining(fd);
}

void Server::closeDraining(int fd)
{
	epoll_ctl(m_EpollFd, EPOLL_CTL_DEL, fd, nullptr);
	close(fd);
	m_Draining.erase(fd);
}

void Server::closeClient(int fd)
{
	// If a script is still running for this client, forget its pipes before the Cgi closes them
	auto it = m_Clients.find(fd);
	if (it != m_Clients.end())
		stopCgiWatch(it->second);

	epoll_ctl(m_EpollFd, EPOLL_CTL_DEL, fd, nullptr);
	close(fd);
	m_Clients.erase(fd);
}

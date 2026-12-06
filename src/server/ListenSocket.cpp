#include "ListenSocket.hpp"
#include "ServerError.hpp"
#include <cerrno>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

ListenSocket::ListenSocket(unsigned short port) : _fd(socket(AF_INET, SOCK_STREAM, 0))
{
	if (_fd < 0)
		throw ServerError("socket", errno);

	const int enableReuseAddress = 1;
	sockaddr_in serverAddress = sockaddr_in();
	serverAddress.sin_family = AF_INET;
	serverAddress.sin_addr.s_addr = htonl(INADDR_ANY);
	serverAddress.sin_port = htons(port);
	try
	{
		if (setsockopt(_fd, SOL_SOCKET, SO_REUSEADDR, &enableReuseAddress, sizeof(enableReuseAddress)) < 0)
			throw ServerError("setsockopt", errno);
		if (fcntl(_fd, F_SETFL, O_NONBLOCK) < 0)
			throw ServerError("fcntl", errno);
		if (bind(_fd, reinterpret_cast<const sockaddr*>(&serverAddress), sizeof(serverAddress)) < 0)
			throw ServerError("bind", errno);
		if (listen(_fd, SOMAXCONN) < 0)
			throw ServerError("listen", errno);
	}
	catch (...)
	{
		close(_fd);
		throw;
	}
}

ListenSocket::~ListenSocket()
{
	close(_fd);
}

int ListenSocket::AcceptConnection() const
{
	int fd = accept(_fd, NULL, NULL);
	if (fd < 0)
		throw ConnectionError("accept failed");
	if (fcntl(fd, F_SETFL, O_NONBLOCK) < 0)
	{
		close(fd);
		throw ConnectionError("failed to set client socket non-blocking");
	}
	return (fd);
}

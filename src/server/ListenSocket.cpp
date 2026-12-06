#include "ListenSocket.hpp"
#include "ServerError.hpp"
#include <cerrno>
#include <fcntl.h>
#include <netdb.h>
#include <sstream>
#include <sys/socket.h>
#include <unistd.h>

// 設定の host と port から、bind に渡すアドレスを求める（IPv4・IPv6 の両方に対応）。
static addrinfo* ResolveAddress(const ListenAddress& address)
{
	addrinfo hints = addrinfo();
	hints.ai_family = AF_UNSPEC;
	hints.ai_socktype = SOCK_STREAM;
	hints.ai_flags = AI_PASSIVE | AI_NUMERICSERV;

	std::ostringstream port;
	port << address.getPort();
	addrinfo* result = NULL;
	const int status = getaddrinfo(address.getHost().c_str(), port.str().c_str(), &hints, &result);
	if (status != 0)
		throw ServerError((std::string("getaddrinfo ") + address.getHost() + ": " + gai_strerror(status)).c_str());
	return (result);
}

static std::string Describe(const ListenAddress& address, const char* operation)
{
	std::ostringstream text;
	text << operation << " " << address.getHost() << ":" << address.getPort();
	return (text.str());
}

ListenSocket::ListenSocket(const ListenAddress& address) : _address(address), _fd(-1)
{
	addrinfo* resolved = ResolveAddress(address);
	try
	{
		_fd = socket(resolved->ai_family, resolved->ai_socktype, resolved->ai_protocol);
		if (_fd < 0)
			throw ServerError(Describe(address, "socket").c_str(), errno);
		const int enableReuseAddress = 1;
		if (setsockopt(_fd, SOL_SOCKET, SO_REUSEADDR, &enableReuseAddress, sizeof(enableReuseAddress)) < 0)
			throw ServerError(Describe(address, "setsockopt").c_str(), errno);
		if (fcntl(_fd, F_SETFL, O_NONBLOCK) < 0)
			throw ServerError(Describe(address, "fcntl").c_str(), errno);
		if (bind(_fd, resolved->ai_addr, resolved->ai_addrlen) < 0)
			throw ServerError(Describe(address, "bind").c_str(), errno);
		if (listen(_fd, SOMAXCONN) < 0)
			throw ServerError(Describe(address, "listen").c_str(), errno);
	}
	catch (...)
	{
		freeaddrinfo(resolved);
		if (_fd >= 0)
			close(_fd);
		throw;
	}
	freeaddrinfo(resolved);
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

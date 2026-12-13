#include "ListenSocket.hpp"
#include "HttpRequests.hpp"
#include "ResponseHelpers.hpp"
#include "ServerError.hpp"
#include "config_parser/ServerConfig.hpp"
#include <algorithm>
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
		// FD_CLOEXEC: CGI の子プロセスに待受ソケットを引き継がせない。
		if (fcntl(_fd, F_SETFL, O_NONBLOCK) < 0 || fcntl(_fd, F_SETFD, FD_CLOEXEC) < 0)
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

static const char* const IPV4_ANY = "0.0.0.0";

void ListenSocket::AddServer(const ServerConfig* server)
{
	if (std::find(_servers.begin(), _servers.end(), server) == _servers.end())
		_servers.push_back(server);
}

// 同じアドレスか、この窓口が 0.0.0.0 で同じポートの IPv4 アドレスなら、この窓口が受ける。
bool ListenSocket::Serves(const ListenAddress& address) const
{
	if (address.getPort() != _address.getPort())
		return (false);
	if (address.getHost() == _address.getHost())
		return (true);
	return (_address.getHost() == IPV4_ANY && address.getHost().find(':') == std::string::npos);
}

static std::string StripPort(const std::string& hostHeader)
{
	if (hostHeader.empty())
		return ("");
	if (hostHeader[0] == '[')
	{
		const std::size_t close = hostHeader.find(']');
		return (close == std::string::npos ? hostHeader : hostHeader.substr(0, close + 1));
	}
	const std::size_t colon = hostHeader.find(':');
	return (colon == std::string::npos ? hostHeader : hostHeader.substr(0, colon));
}

const ServerConfig& ListenSocket::SelectServer(const std::string& hostHeader) const
{
	const std::string host = StripPort(hostHeader);
	if (!host.empty())
	{
		for (std::size_t s = 0; s < _servers.size(); ++s)
		{
			const std::vector<std::string>& names = _servers[s]->getServerNames();
			for (std::size_t n = 0; n < names.size(); ++n)
			{
				if (EqualsIgnoreCase(names[n], host))
					return (*_servers[s]);
			}
		}
	}
	return (DefaultServer());
}

std::size_t ListenSocket::MaxAllowedBodySize() const
{
	std::size_t maxLimit = 0;
	for (std::size_t s = 0; s < _servers.size(); ++s)
	{
		if (_servers[s]->getMaxBodySize() > maxLimit)
			maxLimit = _servers[s]->getMaxBodySize();
		const std::vector<LocationConfig>& locations = _servers[s]->getLocations();
		for (std::size_t l = 0; l < locations.size(); ++l)
		{
			if (locations[l].getMaxBodySize() > maxLimit)
				maxLimit = locations[l].getMaxBodySize();
		}
	}
	return (maxLimit > 0 ? maxLimit : static_cast<std::size_t>(MAXCONTENTLENGTH));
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
	if (fcntl(fd, F_SETFL, O_NONBLOCK) < 0 || fcntl(fd, F_SETFD, FD_CLOEXEC) < 0)
	{
		close(fd);
		throw ConnectionError("failed to set client socket non-blocking");
	}
	return (fd);
}

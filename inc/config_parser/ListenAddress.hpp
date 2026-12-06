#ifndef LISTENADDRESS_HPP
#define LISTENADDRESS_HPP

#include <string>

class ListenAddress
{
	private:
		std::string     host;
		unsigned short  port;

	public:
		ListenAddress(const std::string &addressHost, unsigned short addressPort)
			: host(addressHost), port(addressPort) {}

		const std::string &getHost() const { return host; }
		unsigned short getPort() const { return port; }
};

#endif

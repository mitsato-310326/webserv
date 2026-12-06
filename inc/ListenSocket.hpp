#ifndef LISTENSOCKET_HPP
# define LISTENSOCKET_HPP

# include "config_parser/ListenAddress.hpp"

class ListenSocket
{
	public:
		explicit ListenSocket(const ListenAddress& address);
		~ListenSocket();
		int AcceptConnection() const;
		int GetFd() const { return (_fd); }
		const ListenAddress& GetAddress() const { return (_address); }

	private:
		ListenAddress _address;
		int _fd;
		ListenSocket(const ListenSocket&);
		ListenSocket& operator=(const ListenSocket&);
};

#endif

#ifndef LISTENSOCKET_HPP
# define LISTENSOCKET_HPP

class ListenSocket
{
	public:
		explicit ListenSocket(unsigned short port);
		~ListenSocket();
		int AcceptConnection() const;
		int GetFd() const { return (_fd); }

	private:
		int _fd;
		ListenSocket(const ListenSocket&);
		ListenSocket& operator=(const ListenSocket&);
};

#endif

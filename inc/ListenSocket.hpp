#ifndef LISTENSOCKET_HPP
# define LISTENSOCKET_HPP

# include "config_parser/ListenAddress.hpp"
# include <vector>

class ServerConfig;

class ListenSocket
{
	public:
		explicit ListenSocket(const ListenAddress& address);
		~ListenSocket();
		int AcceptConnection() const;
		int GetFd() const { return (_fd); }
		const ListenAddress& GetAddress() const { return (_address); }
		// この窓口で受けた接続を担当する server 設定。設定ファイルに書かれた順に並ぶ。
		void AddServer(const ServerConfig* server);
		bool Serves(const ListenAddress& address) const;
		// 同じポートに server が複数あるときは、先に書かれたものを使う（バーチャルホストは範囲外）。
		const ServerConfig& DefaultServer() const { return (*_servers.front()); }

	private:
		ListenAddress _address;
		std::vector<const ServerConfig*> _servers;
		int _fd;
		ListenSocket(const ListenSocket&);
		ListenSocket& operator=(const ListenSocket&);
};

#endif

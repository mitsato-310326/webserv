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
		// 同じポートに server が複数あるときは、Host と server_name を照合し、なければ先頭を使う。
		const ServerConfig& DefaultServer() const { return (*_servers.front()); }
		const ServerConfig& SelectServer(const std::string& hostHeader) const;
		// この窓口が担当する server / location の中で最大の client_max_body_size を返す。
		std::size_t MaxAllowedBodySize() const;

	private:
		ListenAddress _address;
		std::vector<const ServerConfig*> _servers;
		int _fd;
		ListenSocket(const ListenSocket&);
		ListenSocket& operator=(const ListenSocket&);
};

#endif

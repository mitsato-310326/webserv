#ifndef EVENTLOOP_HPP
# define EVENTLOOP_HPP

# include "config_parser/ServerConfig.hpp"
# include <csignal>
# include <poll.h>
# include <vector>

class Client;
class ListenSocket;

class EventLoop
{
	public:
		// 設定に書かれた listen をすべて開く。1つでも開けなければ例外。
		explicit EventLoop(const std::vector<ServerConfig>& servers);
		~EventLoop();
		void Run(const volatile std::sig_atomic_t& stopRequested);

	private:
		EventLoop(const EventLoop&);
		EventLoop& operator=(const EventLoop&);
		void OpenListeners();
		void AssignServers();
		void BuildPollSet(std::vector<pollfd>& fds, bool acceptEnabled);
		int PollTimeoutMs() const;
		void HandleClients(const std::vector<pollfd>& fds);
		void AcceptClient(const ListenSocket& listener, std::vector<pollfd>& fds);

		std::vector<ServerConfig> _servers;
		std::vector<ListenSocket*> _listeners;
		std::vector<Client*> _clients;
		// BuildPollSet で決めた、各クライアントの fds 内の位置と数（_clients と同じ添字）
		std::vector<std::size_t> _pollStart;
		std::vector<std::size_t> _pollCount;
};

#endif

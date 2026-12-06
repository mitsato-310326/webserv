#ifndef EVENTLOOP_HPP
# define EVENTLOOP_HPP

# include "ListenSocket.hpp"
# include <csignal>
# include <poll.h>
# include <vector>

class Client;

class EventLoop
{
	public:
		explicit EventLoop(unsigned short port);
		~EventLoop();
		void Run(const volatile std::sig_atomic_t& stopRequested);

	private:
		EventLoop(const EventLoop&);
		EventLoop& operator=(const EventLoop&);
		void BuildPollSet(std::vector<pollfd>& fds, bool acceptEnabled) const;
		void HandleClients(const std::vector<pollfd>& fds);
		void AcceptClient(std::vector<pollfd>& fds);

		ListenSocket _listener;
		std::vector<Client*> _clients;
};

#endif

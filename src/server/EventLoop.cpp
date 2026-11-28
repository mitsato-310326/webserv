#include "EventLoop.hpp"
#include "Client.hpp"
#include "ServerError.hpp"
#include <cerrno>
#include <ctime>
#include <exception>
#include <memory>
#include <iostream>

static const int POLL_TIMEOUT_MS = 1000;
static const int ACCEPT_RETRY_DELAY_SECONDS = 1;
static const int IGNORED_POLL_FD = -1;
static const std::size_t LISTENER_POLL_SLOTS = 1;
static const std::size_t POLL_CAPACITY_GROWTH_FACTOR = 2;

EventLoop::EventLoop(unsigned short port) : _listener(port)
{
}

EventLoop::~EventLoop()
{
	for (std::size_t i = 0; i < _clients.size(); ++i)
		delete _clients[i];
}

void EventLoop::AcceptClient(std::vector<pollfd>& fds)
{
	std::auto_ptr<Client> client(new Client(_listener));
	// 次の poll に必要な領域も、接続を登録する前に確保する。
	const std::size_t clientsAfterAccept = _clients.size() + 1;
	if (fds.capacity() < clientsAfterAccept + LISTENER_POLL_SLOTS)
		fds.reserve(fds.capacity() * POLL_CAPACITY_GROWTH_FACTOR);
	_clients.push_back(client.get());
	client.release();
}

// クライアントの添字は _clients と共通。最後の要素が待受ソケット。
void EventLoop::BuildPollSet(std::vector<pollfd>& fds, bool acceptEnabled) const
{
	fds.clear();
	for (std::size_t i = 0; i < _clients.size(); ++i)
	{
		pollfd entry = {_clients[i]->GetFd(), _clients[i]->PollEvents(), 0};
		fds.push_back(entry);
	}
	pollfd listener = {acceptEnabled ? _listener.GetFd() : IGNORED_POLL_FD, POLLIN, 0};
	fds.push_back(listener);
}

void EventLoop::HandleClients(const std::vector<pollfd>& fds)
{
	const std::time_t now = std::time(NULL);
	// 後ろから処理すると、切断しても未処理の接続の添字は変わらない。
	for (std::size_t remaining = _clients.size(); remaining > 0; --remaining)
	{
		const std::size_t i = remaining - 1;
		try
		{
			if (!_clients[i]->IsIdle(now) &&
				(!fds[i].revents || _clients[i]->HandleEvents(fds[i].revents)))
				continue;
		}
		catch (const std::exception& error)
		{
			std::clog << "client " << fds[i].fd << ": " << error.what() << '\n';
		}
		delete _clients[i];
		_clients.erase(_clients.begin() + i);
	}
}

void EventLoop::Run(const volatile std::sig_atomic_t& stopRequested)
{
	std::vector<pollfd> fds;
	fds.reserve(LISTENER_POLL_SLOTS);
	std::time_t acceptAfter = 0;
	while (!stopRequested)
	{
		BuildPollSet(fds, std::time(NULL) >= acceptAfter);
		const int ready = poll(&fds[0], fds.size(), POLL_TIMEOUT_MS);
		if (ready < 0 && errno != EINTR)
			throw ServerError("poll", errno);
		if (ready < 0 || stopRequested)
			continue;

		const short listenerEvents = fds.back().revents;
		if (listenerEvents & (POLLERR | POLLHUP | POLLNVAL))
			throw ServerError("poll: listening socket is unavailable");
		HandleClients(fds);
		if (listenerEvents & POLLIN)
		{
			try
			{
				AcceptClient(fds);
			}
			catch (const std::exception& error)
			{
				acceptAfter = std::time(NULL) + ACCEPT_RETRY_DELAY_SECONDS;
				std::clog << error.what() << '\n';
			}
		}
	}
}

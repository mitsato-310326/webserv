#include "EventLoop.hpp"
#include "Client.hpp"
#include "ListenSocket.hpp"
#include "ServerError.hpp"
#include <cerrno>
#include <ctime>
#include <exception>
#include <memory>
#include <set>
#include <utility>
#include <iostream>

static const int POLL_TIMEOUT_MS = 1000;
static const int FAST_POLL_TIMEOUT_MS = 50;
static const int ACCEPT_RETRY_DELAY_SECONDS = 1;
static const int IGNORED_POLL_FD = -1;
static const std::size_t POLL_CAPACITY_GROWTH_FACTOR = 2;
// 1クライアントが poll に登録する fd の最大数（ソケット＋CGI のパイプ2本）
static const std::size_t MAX_POLL_FDS_PER_CLIENT = 3;
static const char* const IPV4_ANY = "0.0.0.0";

// 同じ port に 0.0.0.0 があれば、個別の IPv4 アドレスはそちらで受けられるので開かない。
// （両方 bind すると "Address already in use" になる）
static std::vector<ListenAddress> CollectListenAddresses(const std::vector<ServerConfig>& servers)
{
	std::vector<ListenAddress> all;
	for (std::size_t s = 0; s < servers.size(); ++s)
	{
		const std::vector<ListenAddress>& listens = servers[s].getListens();
		all.insert(all.end(), listens.begin(), listens.end());
	}

	std::set<unsigned short> wildcardPorts;
	for (std::vector<ListenAddress>::const_iterator it = all.begin(); it != all.end(); ++it)
	{
		if (it->getHost() == IPV4_ANY)
			wildcardPorts.insert(it->getPort());
	}

	// 設定に書かれた順を保ったまま、重なるものを除く。
	std::set<std::pair<std::string, unsigned short> > seen;
	std::vector<ListenAddress> unique;
	for (std::vector<ListenAddress>::const_iterator it = all.begin(); it != all.end(); ++it)
	{
		const bool isIpv4 = it->getHost().find(':') == std::string::npos;
		if (isIpv4 && it->getHost() != IPV4_ANY && wildcardPorts.count(it->getPort()))
			continue;
		if (seen.insert(std::make_pair(it->getHost(), it->getPort())).second)
			unique.push_back(*it);
	}
	return (unique);
}

EventLoop::EventLoop(const std::vector<ServerConfig>& servers) : _servers(servers)
{
	try
	{
		OpenListeners();
	}
	catch (...)
	{
		for (std::size_t i = 0; i < _listeners.size(); ++i)
			delete _listeners[i];
		throw;
	}
}

void EventLoop::OpenListeners()
{
	const std::vector<ListenAddress> addresses = CollectListenAddresses(_servers);
	if (addresses.empty())
		throw ServerError("no listen address in configuration");
	_listeners.reserve(addresses.size());
	for (std::size_t i = 0; i < addresses.size(); ++i)
	{
		_listeners.push_back(new ListenSocket(addresses[i]));
		std::clog << "listening on " << addresses[i].getHost() << ':' << addresses[i].getPort() << '\n';
	}
	AssignServers();
}

// 各窓口に、その窓口で受ける listen を書いた server を、設定ファイルの順に割り当てる。
// _servers は以後変更しないので、要素へのポインタは EventLoop が生きている間ずっと有効。
void EventLoop::AssignServers()
{
	for (std::size_t s = 0; s < _servers.size(); ++s)
	{
		const std::vector<ListenAddress>& listens = _servers[s].getListens();
		for (std::size_t a = 0; a < listens.size(); ++a)
		{
			for (std::size_t l = 0; l < _listeners.size(); ++l)
			{
				if (_listeners[l]->Serves(listens[a]))
					_listeners[l]->AddServer(&_servers[s]);
			}
		}
	}
}

EventLoop::~EventLoop()
{
	for (std::size_t i = 0; i < _clients.size(); ++i)
		delete _clients[i];
	for (std::size_t i = 0; i < _listeners.size(); ++i)
		delete _listeners[i];
}

void EventLoop::AcceptClient(const ListenSocket& listener, std::vector<pollfd>& fds)
{
	std::auto_ptr<Client> client(new Client(listener));
	// 次の poll に必要な領域も、接続を登録する前に確保する。
	const std::size_t entriesAfterAccept = (_clients.size() + 1) * MAX_POLL_FDS_PER_CLIENT + _listeners.size();
	if (fds.capacity() < entriesAfterAccept)
		fds.reserve(entriesAfterAccept * POLL_CAPACITY_GROWTH_FACTOR);
	_pollStart.reserve(_clients.size() + 1);
	_pollCount.reserve(_clients.size() + 1);
	_clients.push_back(client.get());
	client.release();
}

// 先頭からクライアントごとの fd（ソケット、CGI のパイプ）、その後ろに待受ソケットを _listeners の順で並べる。
void EventLoop::BuildPollSet(std::vector<pollfd>& fds, bool acceptEnabled)
{
	fds.clear();
	_pollStart.resize(_clients.size());
	_pollCount.resize(_clients.size());
	for (std::size_t i = 0; i < _clients.size(); ++i)
	{
		_pollStart[i] = fds.size();
		_pollCount[i] = _clients[i]->AppendPollFds(fds);
	}
	for (std::size_t i = 0; i < _listeners.size(); ++i)
	{
		pollfd listener = {acceptEnabled ? _listeners[i]->GetFd() : IGNORED_POLL_FD, POLLIN, 0};
		fds.push_back(listener);
	}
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
			if (_clients[i]->CheckTimeout(now) &&
				_clients[i]->HandleEvents(&fds[_pollStart[i]], _pollCount[i]))
				continue;
		}
		catch (const std::exception& error)
		{
			std::clog << "client " << _clients[i]->GetFd() << ": " << error.what() << '\n';
		}
		delete _clients[i];
		_clients.erase(_clients.begin() + i);
	}
}

int EventLoop::PollTimeoutMs() const
{
	for (std::size_t i = 0; i < _clients.size(); ++i)
	{
		if (_clients[i]->NeedsFastPoll())
			return (FAST_POLL_TIMEOUT_MS);
	}
	return (POLL_TIMEOUT_MS);
}

void EventLoop::Run(const volatile std::sig_atomic_t& stopRequested)
{
	std::vector<pollfd> fds;
	fds.reserve(_listeners.size());
	std::time_t acceptAfter = 0;
	while (!stopRequested)
	{
		BuildPollSet(fds, std::time(NULL) >= acceptAfter);
		const int ready = poll(&fds[0], fds.size(), PollTimeoutMs());
		if (ready < 0 && errno != EINTR)
			throw ServerError("poll", errno);
		if (ready < 0 || stopRequested)
			continue;

		const std::size_t firstListener = fds.size() - _listeners.size();
		std::vector<short> listenerEvents(_listeners.size());
		for (std::size_t i = 0; i < _listeners.size(); ++i)
		{
			listenerEvents[i] = fds[firstListener + i].revents;
			if (listenerEvents[i] & (POLLERR | POLLHUP | POLLNVAL))
				throw ServerError("poll: listening socket is unavailable");
		}
		HandleClients(fds);
		for (std::size_t i = 0; i < _listeners.size(); ++i)
		{
			if (!(listenerEvents[i] & POLLIN))
				continue;
			try
			{
				AcceptClient(*_listeners[i], fds);
			}
			catch (const std::exception& error)
			{
				acceptAfter = std::time(NULL) + ACCEPT_RETRY_DELAY_SECONDS;
				std::clog << error.what() << '\n';
			}
		}
	}
}

#include "EventLoop.hpp"
#include "ServerError.hpp"
#include <cerrno>
#include <csignal>
#include <cstdlib>
#include <exception>
#include <iostream>

static const unsigned short DEFAULT_LISTEN_PORT = 8080;

static volatile std::sig_atomic_t stopRequested = 0;

static void RequestStop(int)
{
	stopRequested = 1;
}

int main()
{
	try
	{
		if (std::signal(SIGINT, RequestStop) == SIG_ERR)
			throw ServerError("signal", errno);
		EventLoop server(DEFAULT_LISTEN_PORT);
		server.Run(stopRequested);
	}
	catch (const std::exception& error)
	{
		std::cerr << "webserv: " << error.what() << '\n';
		return (EXIT_FAILURE);
	}
	return (EXIT_SUCCESS);
}

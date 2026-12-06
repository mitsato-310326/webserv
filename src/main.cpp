#include "EventLoop.hpp"
#include "ServerError.hpp"
#include "config_parser/ConfigParser.hpp"
#include <cerrno>
#include <csignal>
#include <cstdlib>
#include <exception>
#include <iostream>

// 引数で設定ファイルが渡されなかったときに読む場所。
static const char* const DEFAULT_CONFIG_PATH = "conf/default.conf";

static volatile std::sig_atomic_t stopRequested = 0;

static void RequestStop(int)
{
	stopRequested = 1;
}

int main(int argc, char** argv)
{
	if (argc > 2)
	{
		std::cerr << "usage: " << argv[0] << " [config_file]\n";
		return (EXIT_FAILURE);
	}
	const char* configPath = argc == 2 ? argv[1] : DEFAULT_CONFIG_PATH;
	try
	{
		ConfigParser config;
		config.parse(configPath);
		if (std::signal(SIGINT, RequestStop) == SIG_ERR)
			throw ServerError("signal", errno);
		// 終了した CGI のパイプに書いても、サーバーが SIGPIPE で落ちないようにする。
		if (std::signal(SIGPIPE, SIG_IGN) == SIG_ERR)
			throw ServerError("signal", errno);
		EventLoop server(config.getServers());
		server.Run(stopRequested);
	}
	catch (const std::exception& error)
	{
		std::cerr << "webserv: " << error.what() << '\n';
		return (EXIT_FAILURE);
	}
	return (EXIT_SUCCESS);
}

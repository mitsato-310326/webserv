#include "../../inc/ProcessConnect.hpp"
#include "../../inc/RequestHandler.hpp"
#include "../../inc/StringUtils.hpp"

#include <locale>
#include <sstream>
#include <stdexcept>
#include <unistd.h>

std::vector<std::string> CreateEnvp(const HttpRequests &request,
	const HandlerResult &target)
{
	std::vector<std::string> environment;
	environment.push_back("REQUEST_METHOD=" + request.method);

	const std::size_t queryStart = request.target.find('?');
	environment.push_back("QUERY_STRING=" + (queryStart == std::string::npos
		? std::string() : request.target.substr(queryStart + 1)));

	if (!request.body.empty() || request.contentLength != UNDEFINED || request.chunked)
	{
		std::ostringstream length;
		length.imbue(std::locale::classic());
		length << "CONTENT_LENGTH=" << request.body.size();
		environment.push_back(length.str());
	}
	for (std::size_t i = 0; i < request.headers.size(); ++i)
	{
		if (toUpper(request.headers[i].name) == "CONTENT-TYPE")
		{
			environment.push_back("CONTENT_TYPE=" + request.headers[i].value);
			break;
		}
	}

	std::ostringstream protocol;
	protocol.imbue(std::locale::classic());
	protocol << "SERVER_PROTOCOL=HTTP/" << request.versionMajor << '.' << request.versionMinor;
	environment.push_back(protocol.str());
	environment.push_back("GATEWAY_INTERFACE=CGI/1.1");
	environment.push_back("SCRIPT_FILENAME=" + target.scriptPath);
	environment.push_back("PATH_INFO=" + target.pathInfo);
	return environment;
}

pid_t ProcessConnect(const char *path, char *const argv[],
	char *const envp[], int &outputFd)
{
	int fd[2];

	if (pipe(fd) == -1)
		throw std::runtime_error("pipe failed");

	const pid_t pid = fork();
	if (pid == -1)
	{
		close(fd[0]);
		close(fd[1]);
		throw std::runtime_error("fork failed");
	}
	if (pid == 0)
	{
		close(fd[0]);
		if (dup2(fd[1], STDOUT_FILENO) == -1)
			_exit(126);
		if (fd[1] != STDOUT_FILENO)
			close(fd[1]);
		execve(path, argv, envp);
		_exit(127);
	}

	close(fd[1]);
	outputFd = fd[0];
	return pid;
}

pid_t ProcessConnect(const HttpRequests &request, const HandlerResult &target,
	int &outputFd)
{
	const std::vector<std::string> environment = CreateEnvp(request, target);
	std::vector<char *> envp(environment.size() + 1, NULL);
	for (std::size_t i = 0; i < environment.size(); ++i)
		envp[i] = const_cast<char *>(environment[i].c_str());

	char *argv[] = {const_cast<char *>(target.interpreter.c_str()),
		const_cast<char *>(target.scriptPath.c_str()), NULL};
	return ProcessConnect(target.interpreter.c_str(), argv, &envp[0], outputFd);
}

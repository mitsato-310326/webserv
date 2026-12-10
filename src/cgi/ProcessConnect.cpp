#include "../../inc/ProcessConnect.hpp"
#include "../../inc/RequestHandler.hpp"
#include "../../inc/StringUtils.hpp"

#include "ProcessPipe.hpp"

#include <locale>
#include <sstream>
#include <stdexcept>
#include <unistd.h>

static pid_t StartProcess(const char *path, char *const argv[], char *const envp[],
	int *inputFd, int &outputFd);

pid_t ProcessConnect(const HttpRequests &request, const HandlerResult &target,
	int &inputFd, int &outputFd)
{
	const std::vector<std::string> environment = CreateEnvp(request, target);
	std::vector<char *> envp(environment.size() + 1, NULL);
	for (std::size_t i = 0; i < environment.size(); ++i)
		envp[i] = const_cast<char *>(environment[i].c_str());

	char *argv[] = {const_cast<char *>(target.interpreter.c_str()),
		const_cast<char *>(target.scriptPath.c_str()), NULL};
	const pid_t pid = StartProcess(target.interpreter.c_str(), argv, &envp[0], &inputFd, outputFd);
	if (request.body.empty())
	{
		close(inputFd);
		inputFd = -1;
	}
	return pid;
}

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
	const std::string contentType = SearchInHeader(request.headers, "Content-Type");
	if (!contentType.empty())
		environment.push_back("CONTENT_TYPE=" + contentType);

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
	return StartProcess(path, argv, envp, NULL, outputFd);
}

static pid_t StartProcess(const char *path, char *const argv[], char *const envp[],
	int *inputFd, int &outputFd)
{
	ProcessPipe output;
	ProcessPipe input;
	output.Open("CGI stdout pipe failed");
	if (inputFd)
	{
		input.Open("CGI stdin pipe failed");
		input.PrepareParentEnd(ProcessPipe::Write);
		output.PrepareParentEnd(ProcessPipe::Read);
	}

	const pid_t pid = fork();
	if (pid == -1)
		throw std::runtime_error("fork failed");
	if (pid == 0)
	{
		output.ConnectChildEnd(ProcessPipe::Write, STDOUT_FILENO);
		if (inputFd)
			input.ConnectChildEnd(ProcessPipe::Read, STDIN_FILENO);
		execve(path, argv, envp);
		_exit(127);
	}

	if (inputFd)
		*inputFd = input.ReleaseParentEnd(ProcessPipe::Write);
	outputFd = output.ReleaseParentEnd(ProcessPipe::Read);
	return pid;
}

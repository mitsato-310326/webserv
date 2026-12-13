#include "ProcessConnect.hpp"
#include "RequestHandler.hpp"
#include "ResponseHelpers.hpp"
#include "StringUtils.hpp"

#include "ProcessPipe.hpp"

#include <algorithm>
#include <csignal>
#include <locale>
#include <map>
#include <sstream>
#include <stdexcept>
#include <unistd.h>
#include <utility>

static pid_t StartProcess(const char *path, char *const argv[], char *const envp[],
	int *inputFd, int &outputFd, const char *workDir);

static std::pair<std::string, std::string> SplitDirAndFile(const std::string &path)
{
	const std::size_t slash = path.rfind('/');
	if (slash == std::string::npos)
		return (std::make_pair(std::string("."), path));
	if (slash == 0)
		return (std::make_pair(std::string("/"), path.substr(1)));
	return (std::make_pair(path.substr(0, slash), path.substr(slash + 1)));
}

static std::pair<std::string, std::string> SplitHostAndPort(const std::string &hostHeader)
{
	if (hostHeader.empty())
		return (std::make_pair(std::string("localhost"), std::string()));
	if (hostHeader[0] == '[')
	{
		const std::size_t close = hostHeader.find(']');
		if (close == std::string::npos)
			return (std::make_pair(hostHeader, std::string()));
		const std::string host = hostHeader.substr(0, close + 1);
		if (close + 1 < hostHeader.size() && hostHeader[close + 1] == ':')
			return (std::make_pair(host, hostHeader.substr(close + 2)));
		return (std::make_pair(host, std::string()));
	}
	const std::size_t colon = hostHeader.find(':');
	if (colon == std::string::npos)
		return (std::make_pair(hostHeader, std::string()));
	return (std::make_pair(hostHeader.substr(0, colon), hostHeader.substr(colon + 1)));
}

static std::string HeaderToHttpEnvName(const std::string &name)
{
	std::string envName = "HTTP_" + toUpper(name);
	for (std::size_t i = 5; i < envName.size(); ++i)
	{
		if (envName[i] == '-')
			envName[i] = '_';
	}
	return (envName);
}

static void AppendHttpHeaderEnvs(const std::vector<HttpHeader> &headers,
	std::vector<std::string> &environment)
{
	std::map<std::string, std::string> merged;
	for (std::size_t i = 0; i < headers.size(); ++i)
	{
		const std::string upper = toUpper(headers[i].name);
		if (upper == "CONTENT-TYPE" || upper == "CONTENT-LENGTH")
			continue;
		const std::string key = HeaderToHttpEnvName(upper);
		std::map<std::string, std::string>::iterator existing = merged.find(key);
		if (existing == merged.end())
			merged[key] = headers[i].value;
		else
			existing->second += (key == "HTTP_COOKIE" ? "; " : ", ") + headers[i].value;
	}
	for (std::map<std::string, std::string>::const_iterator it = merged.begin();
		it != merged.end(); ++it)
		environment.push_back(it->first + "=" + it->second);
}

pid_t ProcessConnect(const HttpRequests &request, const HandlerResult &target,
	int &inputFd, int &outputFd, unsigned short serverPort)
{
	const std::vector<std::string> environment = CreateEnvp(request, target, serverPort);
	std::vector<char *> envp(environment.size() + 1, NULL);
	for (std::size_t i = 0; i < environment.size(); ++i)
		envp[i] = const_cast<char *>(environment[i].c_str());

	const std::pair<std::string, std::string> dirAndFile = SplitDirAndFile(target.scriptPath);
	char *argv[] = {const_cast<char *>(target.interpreter.c_str()),
		const_cast<char *>(dirAndFile.second.c_str()), NULL};
	const pid_t pid = StartProcess(target.interpreter.c_str(), argv, &envp[0],
		&inputFd, outputFd, dirAndFile.first.c_str());
	if (request.body.empty())
	{
		close(inputFd);
		inputFd = -1;
	}
	return pid;
}

std::vector<std::string> CreateEnvp(const HttpRequests &request,
	const HandlerResult &target, unsigned short serverPort)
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
	const std::vector<HttpHeader>::const_iterator contentType
		= std::find_if(request.headers.begin(), request.headers.end(), HeaderNamed("Content-Type"));
	if (contentType != request.headers.end() && !contentType->value.empty())
		environment.push_back("CONTENT_TYPE=" + contentType->value);

	std::ostringstream protocol;
	protocol.imbue(std::locale::classic());
	protocol << "SERVER_PROTOCOL=HTTP/" << request.versionMajor << '.' << request.versionMinor;
	environment.push_back(protocol.str());
	environment.push_back("GATEWAY_INTERFACE=CGI/1.1");
	environment.push_back("REDIRECT_STATUS=200");
	environment.push_back("SCRIPT_NAME=" + (target.scriptName.empty() ? target.scriptPath : target.scriptName));
	environment.push_back("SCRIPT_FILENAME=" + target.scriptPath);
	environment.push_back("PATH_INFO=" + target.pathInfo);

	const std::pair<std::string, std::string> hostAndPort = SplitHostAndPort(request.host);
	environment.push_back("SERVER_NAME=" + hostAndPort.first);
	if (!hostAndPort.second.empty())
		environment.push_back("SERVER_PORT=" + hostAndPort.second);
	else if (serverPort != 0)
	{
		std::ostringstream port;
		port.imbue(std::locale::classic());
		port << "SERVER_PORT=" << serverPort;
		environment.push_back(port.str());
	}
	else
		environment.push_back("SERVER_PORT=80");

	AppendHttpHeaderEnvs(request.headers, environment);
	return environment;
}

pid_t ProcessConnect(const char *path, char *const argv[],
	char *const envp[], int &outputFd)
{
	return StartProcess(path, argv, envp, NULL, outputFd, NULL);
}

static pid_t StartProcess(const char *path, char *const argv[], char *const envp[],
	int *inputFd, int &outputFd, const char *workDir)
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
		std::signal(SIGPIPE, SIG_DFL);
		if (workDir && chdir(workDir) == -1)
			_exit(126);
		execve(path, argv, envp);
		_exit(127);
	}

	if (inputFd)
		*inputFd = input.ReleaseParentEnd(ProcessPipe::Write);
	outputFd = output.ReleaseParentEnd(ProcessPipe::Read);
	return pid;
}

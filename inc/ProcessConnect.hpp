#ifndef PROCESS_CONNECT_HPP
#define PROCESS_CONNECT_HPP

#include <sys/types.h>
#include <string>
#include <vector>

struct HttpRequests;
struct HandlerResult;

std::vector<std::string> CreateEnvp(const HttpRequests &request,
	const HandlerResult &target, unsigned short serverPort = 0);

// On success the caller owns outputFd and is responsible for reaping the child.
pid_t ProcessConnect(const char *path, char *const argv[],
	char *const envp[], int &outputFd);

// The caller owns both nonblocking fds and reaps the child.
// inputFd is -1 for an empty body. Otherwise close it after sending request.body.
pid_t ProcessConnect(const HttpRequests &request, const HandlerResult &target,
	int &inputFd, int &outputFd, unsigned short serverPort = 0);

#endif

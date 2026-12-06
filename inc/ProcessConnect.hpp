#ifndef PROCESS_CONNECT_HPP
#define PROCESS_CONNECT_HPP

#include <sys/types.h>

// On success the caller owns outputFd and is responsible for reaping the child.
pid_t ProcessConnect(const char *path, char *const argv[],
	char *const envp[], int &outputFd);

#endif

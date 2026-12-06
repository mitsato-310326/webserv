#include "../../inc/ProcessConnect.hpp"

#include <stdexcept>
#include <unistd.h>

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

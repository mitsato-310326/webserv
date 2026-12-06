#include "../inc/ProcessConnect.hpp"

#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <sys/wait.h>
#include <unistd.h>

static std::string captureOutput(char *path, char **argv, char **envp)
{
	std::ostringstream output;
	int outputFd;
	const pid_t pid = ProcessConnect(path, argv, envp, outputFd);

	char buffer[4096];
	ssize_t count;
	while ((count = read(outputFd, buffer, sizeof(buffer))) > 0)
		output.write(buffer, static_cast<std::streamsize>(count));
	close(outputFd);

	int status;
	if (waitpid(pid, &status, 0) == -1)
		throw std::runtime_error("waitpid failed");
	if (count < 0 || !output)
		throw std::runtime_error("could not capture child output");
	if (!WIFEXITED(status) || WEXITSTATUS(status) != 0)
		throw std::runtime_error("child process failed");
	return output.str();
}

int main(int argc, char **argv, char **envp)
{
	if (argc < 2)
	{
		std::cerr << "Usage: " << argv[0] << " executable [args...]\n";
		return 1;
	}
	try
	{
		std::cout << captureOutput(argv[1], argv + 1, envp);
	}
	catch (const std::exception &error)
	{
		std::cerr << error.what() << '\n';
		return 1;
	}
}

#include "ProcessPipe.hpp"

#include <fcntl.h>
#include <stdexcept>
#include <unistd.h>

ProcessPipe::ProcessPipe()
{
	_fds[Read] = -1;
	_fds[Write] = -1;
}

ProcessPipe::~ProcessPipe()
{
	Close(Read);
	Close(Write);
}

void ProcessPipe::Open(const char* error)
{
	int fds[2];
	if (pipe(fds) == -1)
		throw std::runtime_error(error);
	_fds[Read] = fds[Read];
	_fds[Write] = fds[Write];
}

void ProcessPipe::PrepareParentEnd(End end)
{
	const int fd = _fds[end];
	if (fcntl(fd, F_SETFL, O_NONBLOCK) == -1
		|| fcntl(fd, F_SETFD, FD_CLOEXEC) == -1)
		throw std::runtime_error("CGI pipe configuration failed");
}

void ProcessPipe::ConnectChildEnd(End end, int standardFd)
{
	Close(Opposite(end));
	if (dup2(_fds[end], standardFd) == -1)
		_exit(126);
	if (_fds[end] != standardFd)
		Close(end);
}

int ProcessPipe::ReleaseParentEnd(End end)
{
	Close(Opposite(end));
	const int fd = _fds[end];
	_fds[end] = -1;
	return fd;
}

ProcessPipe::End ProcessPipe::Opposite(End end)
{
	return end == Read ? Write : Read;
}

void ProcessPipe::Close(End end)
{
	if (_fds[end] != -1)
		close(_fds[end]);
	_fds[end] = -1;
}

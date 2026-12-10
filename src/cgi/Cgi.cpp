#include "Cgi.hpp"
#include "CgiResponseParser.hpp"
#include "ProcessConnect.hpp"

#include <cerrno>
#include <csignal>
#include <stdexcept>
#include <sys/wait.h>
#include <unistd.h>

static void CloseFd(int& fd)
{
	if (fd >= 0)
		close(fd);
	fd = -1;
}

Cgi::Cgi()
	: _pid(-1), _inputFd(-1), _outputFd(-1), _status(0), _finished(false),
	  _cancelled(false), _startedAt(0), _written(0)
{
}

Cgi::~Cgi()
{
	Kill();
	if (_pid > 0)
	{
		while (waitpid(_pid, &_status, 0) == -1 && errno == EINTR)
		{
		}
	}
}

void Cgi::Start(const HttpRequests& request, const HandlerResult& target)
{
	if (_pid > 0 || _finished || _cancelled)
		throw std::logic_error("CGI instances can only start once");
	_body = request.body;
	_startedAt = std::time(NULL);
	_pid = ProcessConnect(request, target, _inputFd, _outputFd);
}

int Cgi::InputFd() const
{
	return (_inputFd);
}

int Cgi::OutputFd() const
{
	return (_outputFd);
}

void Cgi::OnWritable()
{
	if (_inputFd < 0)
		return;
	const ssize_t count = write(_inputFd, _body.data() + _written, _body.size() - _written);
	if (count <= 0)
		throw std::runtime_error("Could not write CGI stdin");
	_written += static_cast<std::size_t>(count);
	if (_written == _body.size())
		CloseFd(_inputFd);
}

void Cgi::OnReadable()
{
	if (_outputFd < 0)
		return;
	char buffer[4096];
	const ssize_t count = read(_outputFd, buffer, sizeof(buffer));
	if (count < 0)
		throw std::runtime_error("Could not read CGI stdout");
	if (count == 0)
		CloseFd(_outputFd);
	else
		_output.append(buffer, static_cast<std::size_t>(count));
}

bool Cgi::IsComplete()
{
	if (_outputFd >= 0 || _pid < 0)
		return (_finished);
	const pid_t result = waitpid(_pid, &_status, WNOHANG);
	if (result == 0 || (result == -1 && errno == EINTR))
		return (false);
	if (result == -1)
	{
		if (errno == ECHILD)
			_pid = -1;
		throw std::runtime_error("Could not reap CGI child");
	}
	_pid = -1;
	_finished = true;
	CloseFd(_inputFd);
	return (true);
}

bool Cgi::IsTimedOut(std::time_t now, double timeoutSeconds) const
{
	return (_pid > 0 && !_cancelled && std::difftime(now, _startedAt) >= timeoutSeconds);
}

void Cgi::Kill()
{
	CloseFd(_inputFd);
	CloseFd(_outputFd);
	if (_pid > 0 && !_cancelled)
	{
		kill(_pid, SIGKILL);
		_cancelled = true;
	}
}

HttpResponse Cgi::BuildResponse() const
{
	if (!_finished)
		throw std::logic_error("CGI response is not complete");
	if (_cancelled || !WIFEXITED(_status) || WEXITSTATUS(_status) != 0)
		throw std::runtime_error("CGI child failed");
	return (CgiResponseParser::Parse(_output));
}

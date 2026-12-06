// 仮実装: イベントループへの組み込みを確認するための最小限の中身。
// issue #8 の担当者が、inc/Cgi.hpp の形を保ったまま本実装に置き換える。
#include "Cgi.hpp"
#include "HttpError.hpp"
#include "ServerError.hpp"
#include <cctype>
#include <cerrno>
#include <csignal>
#include <cstdlib>
#include <fcntl.h>
#include <sstream>
#include <sys/wait.h>
#include <unistd.h>
#include <vector>

static const int CGI_TIMEOUT_SECONDS = 5;
static const std::size_t READ_CHUNK_BYTES = 4096;

static std::string HeaderValue(const HttpRequests& request, const std::string& name)
{
	for (std::size_t i = 0; i < request.headers.size(); ++i)
	{
		const std::string& current = request.headers[i].name;
		if (current.size() != name.size())
			continue;
		bool same = true;
		for (std::size_t c = 0; c < name.size() && same; ++c)
			same = std::toupper(static_cast<unsigned char>(current[c])) == std::toupper(static_cast<unsigned char>(name[c]));
		if (same)
			return (request.headers[i].value);
	}
	return ("");
}

static std::vector<std::string> BuildEnvironment(const HttpRequests& request, const std::string& scriptPath)
{
	std::ostringstream length;
	length << request.body.size();
	std::vector<std::string> env;
	env.push_back("GATEWAY_INTERFACE=CGI/1.1");
	env.push_back("SERVER_PROTOCOL=HTTP/1.1");
	env.push_back("REQUEST_METHOD=" + request.method);
	env.push_back("QUERY_STRING=" + request.query);
	env.push_back("CONTENT_LENGTH=" + length.str());
	env.push_back("CONTENT_TYPE=" + HeaderValue(request, "Content-Type"));
	env.push_back("SCRIPT_FILENAME=" + scriptPath);
	env.push_back("PATH_INFO=" + request.path);
	env.push_back("REDIRECT_STATUS=200");
	return (env);
}

static void SetNonBlocking(int fd)
{
	if (fcntl(fd, F_SETFL, O_NONBLOCK) < 0)
		throw ServerError("fcntl", errno);
}

Cgi::Cgi(const HttpRequests& request, const std::string& scriptPath, const std::string& interpreter)
	: _request(request), _scriptPath(scriptPath), _interpreter(interpreter), _written(0),
	  _startedAt(std::time(NULL)), _pid(-1), _inputFd(-1), _outputFd(-1)
{
}

Cgi::~Cgi()
{
	CloseInput();
	CloseOutput();
	Kill();
}

void Cgi::Start()
{
	int input[2];
	int output[2];
	if (pipe(input) < 0)
		throw ServerError("pipe", errno);
	if (pipe(output) < 0)
	{
		close(input[0]);
		close(input[1]);
		throw ServerError("pipe", errno);
	}
	_pid = fork();
	if (_pid < 0)
	{
		close(input[0]);
		close(input[1]);
		close(output[0]);
		close(output[1]);
		throw ServerError("fork", errno);
	}
	if (_pid == 0)
	{
		dup2(input[0], STDIN_FILENO);
		dup2(output[1], STDOUT_FILENO);
		close(input[0]);
		close(input[1]);
		close(output[0]);
		close(output[1]);
		const std::string::size_type slash = _scriptPath.rfind('/');
		const std::string directory = slash == std::string::npos ? "." : _scriptPath.substr(0, slash + 1);
		const std::string script = slash == std::string::npos ? _scriptPath : _scriptPath.substr(slash + 1);
		if (chdir(directory.c_str()) < 0)
			std::exit(EXIT_FAILURE);
		const std::vector<std::string> env = BuildEnvironment(_request, _scriptPath);
		std::vector<char*> envp;
		for (std::size_t i = 0; i < env.size(); ++i)
			envp.push_back(const_cast<char*>(env[i].c_str()));
		envp.push_back(NULL);
		char* argv[] = {const_cast<char*>(_interpreter.c_str()), const_cast<char*>(script.c_str()), NULL};
		execve(argv[0], argv, &envp[0]);
		std::exit(EXIT_FAILURE);
	}
	close(input[0]);
	close(output[1]);
	_inputFd = input[1];
	_outputFd = output[0];
	_startedAt = std::time(NULL);
	SetNonBlocking(_inputFd);
	SetNonBlocking(_outputFd);
	if (_request.body.empty())
		CloseInput();
}

bool Cgi::OnWritable()
{
	if (_inputFd < 0)
		return (false);
	const ssize_t n = write(_inputFd, _request.body.data() + _written, _request.body.size() - _written);
	if (n <= 0)
	{
		CloseInput();
		return (false);
	}
	_written += n;
	if (_written < _request.body.size())
		return (true);
	CloseInput();
	return (false);
}

bool Cgi::OnReadable()
{
	if (_outputFd < 0)
		return (false);
	char buffer[READ_CHUNK_BYTES];
	const ssize_t n = read(_outputFd, buffer, sizeof(buffer));
	if (n <= 0)
	{
		CloseOutput();
		Reap();
		return (false);
	}
	_output.append(buffer, n);
	return (true);
}

bool Cgi::IsTimedOut(std::time_t now) const
{
	return (std::difftime(now, _startedAt) >= CGI_TIMEOUT_SECONDS);
}

void Cgi::Kill()
{
	if (_pid > 0)
	{
		kill(_pid, SIGKILL);
		waitpid(_pid, NULL, 0);
		_pid = -1;
	}
}

// 出力を読み終えた後なので、子プロセスはほぼ終わっている。終わっていなければ止める。
void Cgi::Reap()
{
	if (_pid > 0 && waitpid(_pid, NULL, WNOHANG) == _pid)
		_pid = -1;
	Kill();
}

void Cgi::CloseInput()
{
	if (_inputFd >= 0)
		close(_inputFd);
	_inputFd = -1;
}

void Cgi::CloseOutput()
{
	if (_outputFd >= 0)
		close(_outputFd);
	_outputFd = -1;
}

// "Status: 404 Not Found" の先頭3桁を番号として読む。数字でない・範囲外なら 502。
static int ParseStatus(const std::string& value)
{
	if (value.size() < 3 || !std::isdigit(static_cast<unsigned char>(value[0]))
		|| !std::isdigit(static_cast<unsigned char>(value[1])) || !std::isdigit(static_cast<unsigned char>(value[2]))
		|| (value.size() > 3 && value[3] != ' '))
		throw HttpError(502);
	const int status = std::atoi(value.substr(0, 3).c_str());
	if (status < 100 || status > 599)
		throw HttpError(502);
	return (status);
}

HttpResponse Cgi::BuildResponse() const
{
	std::string::size_type end = _output.find("\r\n\r\n");
	std::string::size_type bodyStart = end + 4;
	if (end == std::string::npos)
	{
		end = _output.find("\n\n");
		bodyStart = end + 2;
	}
	if (end == std::string::npos)
		throw HttpError(502);

	HttpResponse response(200);
	std::string contentType = "text/html";
	std::istringstream headers(_output.substr(0, end));
	std::string line;
	while (std::getline(headers, line))
	{
		if (!line.empty() && line[line.size() - 1] == '\r')
			line.erase(line.size() - 1);
		const std::string::size_type colon = line.find(':');
		if (colon == std::string::npos)
			throw HttpError(502);
		const std::string name = line.substr(0, colon);
		std::string value = line.substr(colon + 1);
		value.erase(0, value.find_first_not_of(" \t"));
		if (name == "Status")
			response.SetStatus(ParseStatus(value));
		else if (name == "Content-Type")
			contentType = value;
		else
			response.SetHeader(name, value);
	}
	response.SetBody(_output.substr(bodyStart), contentType);
	return (response);
}

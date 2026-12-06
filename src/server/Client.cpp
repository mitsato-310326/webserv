#include "Client.hpp"

#include "Cgi.hpp"
#include "HttpError.hpp"
#include "ListenSocket.hpp"
#include "RequestHandler.hpp"
#include "ResponseHelpers.hpp"
#include "ServerError.hpp"
#include <exception>
#include <iostream>
#include <sys/socket.h>
#include <unistd.h>

static const std::size_t RECEIVE_BUFFER_BYTES = 4096;
static const int IDLE_TIMEOUT_SECONDS = 3;

Client::Client(const ListenSocket& listener)
	: _sent(0), _state(Reading), _lastActivity(std::time(NULL)), _server(&listener.DefaultServer()),
	  _cgi(NULL), _fd(listener.AcceptConnection())
{
}

Client::~Client()
{
	delete _cgi;
	close(_fd);
}

std::size_t Client::AppendPollFds(std::vector<pollfd>& fds) const
{
	// CGI 実行中もソケットを読み取りで登録し、相手が切断したことに気づけるようにする。
	const short socketEvents = _state == SendingThenClose ? POLLOUT : POLLIN;
	pollfd socket = {_fd, socketEvents, 0};
	fds.push_back(socket);
	if (_state != RunningCgi)
		return (1);
	std::size_t added = 1;
	if (_cgi->InputFd() >= 0)
	{
		pollfd input = {_cgi->InputFd(), POLLOUT, 0};
		fds.push_back(input);
		++added;
	}
	if (_cgi->OutputFd() >= 0)
	{
		pollfd output = {_cgi->OutputFd(), POLLIN, 0};
		fds.push_back(output);
		++added;
	}
	return (added);
}

bool Client::CheckTimeout(std::time_t now)
{
	const bool idle = std::difftime(now, _lastActivity) >= IDLE_TIMEOUT_SECONDS;
	switch (_state)
	{
		case Reading:
			// 何も届いていない接続は黙って閉じる。途中まで届いて止まったものには 408 を返す。
			if (!idle)
				return (true);
			if (_buffer.empty())
				return (false);
			_lastActivity = now;
			PrepareResponse(MakeErrorResponse(408, _server));
			return (true);
		case RunningCgi:
			if (_cgi->IsTimedOut(now))
				FinishCgi(MakeErrorResponse(504, _server));
			return (true);
		case SendingThenClose:
			return (!idle);
	}
	return (false);
}

bool Client::HandleEvents(const pollfd* entries, std::size_t count)
{
	if (!HandleSocket(entries[0].revents))
		return (false);
	for (std::size_t i = 1; i < count && _state == RunningCgi; ++i)
		HandleCgi(entries[i]);
	return (true);
}

bool Client::HandleSocket(short events)
{
	if (events & (POLLERR | POLLNVAL))
		throw ConnectionError("client socket unavailable");
	switch (_state)
	{
		case Reading:
			if (events & POLLIN)
				return (ReadRequest());
			break;
		case RunningCgi:
			if (events & POLLIN)
				return (WatchDisconnect());
			break;
		case SendingThenClose:
			if (events & POLLOUT)
				return (WriteResponse());
			break;
	}
	return (!(events & POLLHUP));
}

// poll がそのパイプについて何か知らせたときだけ、1回だけ読み書きする。
void Client::HandleCgi(const pollfd& entry)
{
	if (!entry.revents)
		return;
	if (entry.fd == _cgi->InputFd())
		_cgi->OnWritable();
	else if (entry.fd == _cgi->OutputFd())
		_cgi->OnReadable();
	if (_cgi->OutputFd() >= 0)
		return;
	try
	{
		FinishCgi(_cgi->BuildResponse());
	}
	catch (const HttpError& error)
	{
		FinishCgi(MakeErrorResponse(error.Status(), _server));
	}
}

// CGI の実行中に届いたデータは使わない（1接続1リクエスト）。0 バイトなら相手が切断した。
bool Client::WatchDisconnect()
{
	char buf[RECEIVE_BUFFER_BYTES];
	
	const ssize_t n = recv(_fd, buf, sizeof(buf), 0);
	if (n < 0)
		throw ConnectionError("recv failed");
	return (n > 0);
}

// 受け取った分をためて、パーサーにかける。
bool Client::ReadRequest()
{
	char buf[RECEIVE_BUFFER_BYTES];
	const ssize_t n = recv(_fd, buf, sizeof(buf), 0);
	switch (n)
	{
		case -1:
			throw ConnectionError("recv failed");
		case 0:
			if (_buffer.empty())
				return (false);
			PrepareResponse(MakeErrorResponse(400, _server));
			break;
		default:
			_lastActivity = std::time(NULL);
			_buffer.append(buf, n);
			OnParseResult(_parser.RequestsParser(_buffer));
	}
	return (true);
}

// パーサが返したエラーの理由を、返すステータス番号に置き換える。
static int StatusForParseError(ParseErrorReason reason)
{
	switch (reason)
	{
		case BodyTooLarge:
			return (413);
		case UnsupportedTransferEncoding:
			return (501);
		default:
			return (400);
	}
}

// パーサーの答えで次を決める。まだ途中なら待ち、壊れていればエラーを返し、そろったら処理に渡す。
void Client::OnParseResult(const ParseResult& result)
{
	switch (result.status)
	{
		case NeedMoreData:
			return;
		case ParseError:
			PrepareResponse(MakeErrorResponse(StatusForParseError(result.errorReason), _server));
			return;
		case Complete:
			OnRequestComplete(_parser.GetRequest());
			return;
		case ParseLoad:
			throw ConnectionError("parser returned an internal state");
	}
}

// リクエストが全部そろった。返事を用意するか、CGI を始める。
// いまは1接続につき1リクエストを処理し、返事を送ったら切断する（Connection: close）。
void Client::OnRequestComplete(const HttpRequests& request)
{
	const HandlerResult next = RequestHandler::Handle(request, *_server);
	switch (next.kind)
	{
		case HandlerResult::Respond:
			PrepareResponse(next.response);
			break;
		case HandlerResult::RunCgi:
			StartCgi(request, next.scriptPath, next.interpreter);
			break;
	}
}

void Client::StartCgi(const HttpRequests& request, const std::string& scriptPath, const std::string& interpreter)
{
	try
	{
		_cgi = new Cgi(request, scriptPath, interpreter);
		_cgi->Start();
		_state = RunningCgi;
	}
	catch (const std::exception& error)
	{
		std::clog << "cgi: " << error.what() << '\n';
		FinishCgi(MakeErrorResponse(500, _server));
	}
}

void Client::FinishCgi(const HttpResponse& response)
{
	delete _cgi;
	_cgi = NULL;
	_lastActivity = std::time(NULL);
	PrepareResponse(response);
}

void Client::PrepareResponse(const HttpResponse& response)
{
	_response = response.Serialize();
	_sent = 0;
	_state = SendingThenClose;
}

bool Client::WriteResponse()
{
	const ssize_t n = send(_fd, _response.c_str() + _sent, _response.size() - _sent, MSG_NOSIGNAL);
	if (n <= 0)
		throw ConnectionError("send made no progress");
	_lastActivity = std::time(NULL);
	_sent += n;
	return (_sent < _response.size());
}

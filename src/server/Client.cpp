#include "Client.hpp"

#include "HttpError.hpp"
#include "ListenSocket.hpp"
#include "RequestHandler.hpp"
#include "ResponseHelpers.hpp"
#include "ServerError.hpp"
#include "StringUtils.hpp"
#include <sys/socket.h>
#include <unistd.h>

static const std::size_t RECEIVE_BUFFER_BYTES = 4096;
static const int IDLE_TIMEOUT_SECONDS = 3;
static const double CGI_TIMEOUT_SECONDS = 5.0;

static bool HasConnectionToken(const HttpRequests& request, const std::string& token)
{
	for (std::size_t i = 0; i < request.headers.size(); ++i)
	{
		if (!EqualsIgnoreCase(request.headers[i].name, "Connection"))
			continue;
		const std::vector<std::string> parts = csplit(request.headers[i].value, ',');
		for (std::size_t j = 0; j < parts.size(); ++j)
		{
			if (EqualsIgnoreCase(strtrim(parts[j], " \t"), token))
				return (true);
		}
	}
	return (false);
}

static bool ShouldCloseConnection(const HttpRequests& request)
{
	if (HasConnectionToken(request, "close"))
		return (true);
	if (request.versionMajor > 1 || (request.versionMajor == 1 && request.versionMinor >= 1))
		return (false);
	return (!HasConnectionToken(request, "keep-alive"));
}

Client::Client(const ListenSocket& listener)
	: _parser(listener.MaxAllowedBodySize()), _sent(0), _state(Reading),
	  _closeAfterSend(true), _lastActivity(std::time(NULL)),
	  _listener(&listener), _server(&listener.DefaultServer()),
	  _fd(listener.AcceptConnection())
{
}

Client::~Client()
{
	_cgi.reset();
	close(_fd);
}

std::size_t Client::AppendPollFds(std::vector<pollfd>& fds) const
{
	short socketEvents = 0;
	switch (_state)
	{
		case Reading:
			socketEvents = POLLIN;
			break;
		case RunningCgi:
			socketEvents = 0;
			break;
		case Sending:
			socketEvents = POLLOUT;
			break;
	}
	pollfd socket = {_fd, socketEvents, 0};
	fds.push_back(socket);
	std::size_t added = 1;
	if (_state == RunningCgi && _cgi.get())
	{
		if (_cgi->InputFd() >= 0)
		{
			pollfd in = {_cgi->InputFd(), POLLOUT, 0};
			fds.push_back(in);
			++added;
		}
		if (_cgi->OutputFd() >= 0)
		{
			pollfd out = {_cgi->OutputFd(), POLLIN, 0};
			fds.push_back(out);
			++added;
		}
	}
	return (added);
}

bool Client::NeedsFastPoll() const
{
	return (_state == RunningCgi && _cgi.get()
		&& _cgi->InputFd() < 0 && _cgi->OutputFd() < 0);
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
			PrepareResponse(MakeErrorResponse(408, _server), true);
			return (true);
		case RunningCgi:
			TryFinishCgi();
			if (_state != RunningCgi || !_cgi.get())
				return (true);
			if (_cgi->IsTimedOut(now, CGI_TIMEOUT_SECONDS))
			{
				_cgi->Kill();
				_cgi.reset();
				PrepareResponse(MakeErrorResponse(504, _server), true);
			}
			return (true);
		case Sending:
			return (!idle);
	}
	return (false);
}

bool Client::HandleEvents(const pollfd* entries, std::size_t count)
{
	if (!HandleSocket(entries[0].revents))
		return (false);
	if (_state == RunningCgi && _cgi.get() && count > 1)
		HandleCgiEvents(entries + 1, count - 1);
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
			break;
		case Sending:
			if (events & POLLOUT)
				return (WriteResponse());
			break;
	}
	return (!(events & POLLHUP));
}

void Client::HandleCgiEvents(const pollfd* entries, std::size_t count)
{
	try
	{
		for (std::size_t i = 0; i < count && _cgi.get(); ++i)
		{
			const int fd = entries[i].fd;
			const short revents = entries[i].revents;
			if (revents == 0)
				continue;
			if (_cgi->InputFd() >= 0 && fd == _cgi->InputFd())
			{
				if (revents & (POLLERR | POLLHUP | POLLNVAL))
					_cgi->CloseInput();
				else if (revents & POLLOUT)
					_cgi->OnWritable();
			}
			else if (_cgi->OutputFd() >= 0 && fd == _cgi->OutputFd())
			{
				if (revents & (POLLIN | POLLHUP | POLLERR))
					_cgi->OnReadable();
				else if (revents & POLLNVAL)
					throw HttpError(502);
			}
		}
		TryFinishCgi();
	}
	catch (const HttpError& error)
	{
		_cgi.reset();
		PrepareResponse(MakeErrorResponse(error.Status(), _server), true);
	}
}

void Client::TryFinishCgi()
{
	if (_state != RunningCgi || !_cgi.get())
		return;
	try
	{
		if (!_cgi->IsComplete())
			return;
		const HttpResponse response = _cgi->BuildResponse();
		_cgi.reset();
		PrepareResponse(response, _closeAfterSend);
	}
	catch (const HttpError& error)
	{
		_cgi.reset();
		PrepareResponse(MakeErrorResponse(error.Status(), _server), true);
	}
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
			PrepareResponse(MakeErrorResponse(400, _server), true);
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
			PrepareResponse(MakeErrorResponse(StatusForParseError(result.errorReason), _server), true);
			return;
		case Complete:
		{
			const HttpRequests request = _parser.GetRequest();
			_buffer.erase(0, result.consumed);
			OnRequestComplete(request);
			return;
		}
		case ParseLoad:
			throw ConnectionError("parser returned an internal state");
	}
}

// リクエストが全部そろった。Host で server を選び、返事を用意するか CGI を始める。
void Client::OnRequestComplete(const HttpRequests& request)
{
	_server = &_listener->SelectServer(request.host);
	_closeAfterSend = ShouldCloseConnection(request);
	const HandlerResult next = RequestHandler::Handle(request, *_server);
	switch (next.kind)
	{
		case HandlerResult::Respond:
			PrepareResponse(next.response, _closeAfterSend);
			break;
		case HandlerResult::RunCgi:
			try
			{
				_cgi.reset(new Cgi());
				_cgi->Start(request, next, _listener->GetAddress().getPort());
				_state = RunningCgi;
			}
			catch (const HttpError& error)
			{
				_cgi.reset();
				PrepareResponse(MakeErrorResponse(error.Status(), _server), true);
			}
			break;
	}
}

void Client::PrepareResponse(HttpResponse response, bool closeConnection)
{
	_closeAfterSend = closeConnection;
	response.SetCloseConnection(closeConnection);
	_response = response.Serialize();
	_sent = 0;
	_lastActivity = std::time(NULL);
	_state = Sending;
}

bool Client::WriteResponse()
{
	const ssize_t n = send(_fd, _response.c_str() + _sent, _response.size() - _sent, MSG_NOSIGNAL);
	if (n <= 0)
		throw ConnectionError("send made no progress");
	_lastActivity = std::time(NULL);
	_sent += static_cast<std::size_t>(n);
	if (_sent < _response.size())
		return (true);
	if (_closeAfterSend)
		return (false);
	ResetForNextRequest();
	return (true);
}

void Client::ResetForNextRequest()
{
	_response.clear();
	_sent = 0;
	_server = &_listener->DefaultServer();
	_parser = HttpRequestsParser(_listener->MaxAllowedBodySize());
	_state = Reading;
	_lastActivity = std::time(NULL);
	if (!_buffer.empty())
		OnParseResult(_parser.RequestsParser(_buffer));
}

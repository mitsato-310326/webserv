#include "Client.hpp"

#include "ListenSocket.hpp"
#include "ServerError.hpp"
#include <iostream>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>

static const std::size_t RECEIVE_BUFFER_BYTES = 4096;
static const int IDLE_TIMEOUT_SECONDS = 3;

Client::Client(const ListenSocket& listener)
	: _sent(0), _state(Reading), _lastActivity(std::time(NULL)), _fd(listener.AcceptConnection())
{
}

Client::~Client()
{
	close(_fd);
}

bool Client::IsIdle(std::time_t now) const
{
	return (std::difftime(now, _lastActivity) >= IDLE_TIMEOUT_SECONDS);
}

short Client::PollEvents() const
{
	return (_state == Reading ? POLLIN : POLLOUT);
}

bool Client::HandleEvents(short events)
{
	if (events & (POLLERR | POLLNVAL))
		throw ConnectionError("client socket unavailable");
	switch (_state)
	{
		case Reading:
			if (events & POLLIN)
				return (ReadRequest());
			break;
		case SendingThenClose:
			if (events & POLLOUT)
				return (WriteResponse());
			break;
	}
	return (!(events & POLLHUP));
}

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
			PrepareBadRequest();
			break;
		default:
			_lastActivity = std::time(NULL);
			AppendData(buf, n);
	}
	return (true);
}

// CGI・静的配信の接続前は、完成した要求の受け渡しだけを記録する。
static void HandleRequest(const HttpRequests& request)
{
	std::clog << "[request complete] body: " << request.body.size() << " bytes\n";
}

void Client::AppendData(const char* data, std::size_t len)
{
	_buffer.append(data, len);
	do
	{
		const ParseResult result = _parser.RequestsParser(_buffer);
		switch (result.status)
		{
			case NeedMoreData:
				return;
			case ParseError:
				PrepareBadRequest();
				return;
			case Complete:
				HandleRequest(_parser.GetRequest());
				_buffer.erase(0, result.consumed);
				_parser = HttpRequestsParser();
				break;
			case ParseLoad:
				throw ConnectionError("parser returned an internal state");
		}
	} while (!_buffer.empty());
}

void Client::PrepareBadRequest()
{
	_response = "HTTP/1.1 400 Bad Request\r\nConnection: close\r\nContent-Length: 0\r\n\r\n";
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

#ifndef CLIENT_HPP
# define CLIENT_HPP

# include "HttpRequestsParser.hpp"
# include "HttpResponse.hpp"
# include <cstddef>
# include <ctime>
# include <string>

class ListenSocket;
class ServerConfig;

class Client
{
	public:
		explicit Client(const ListenSocket& listener);
		~Client();
		int GetFd() const { return (_fd); }
		short PollEvents() const;
		bool IsIdle(std::time_t now) const;
		// false は通常の切断。通信失敗は例外で通知する。
		bool HandleEvents(short events);

	private:
		Client(const Client&);
		Client& operator=(const Client&);

		enum State
		{
			Reading,
			SendingThenClose
		};
		bool ReadRequest();
		bool WriteResponse();
		void AppendData(const char* data, std::size_t len);
		void PrepareResponse(const HttpResponse& response);

		std::string _buffer;
		std::string _response;
		HttpRequestsParser _parser;
		std::size_t _sent;
		State _state;
		std::time_t _lastActivity;
		const ServerConfig* _server; // 受け付けた窓口の担当。EventLoop が持つ設定を指す
		int _fd;
};

#endif

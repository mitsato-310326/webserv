#ifndef CLIENT_HPP
# define CLIENT_HPP

# include "HttpRequestsParser.hpp"
# include "HttpResponse.hpp"
# include <cstddef>
# include <ctime>
# include <poll.h>
# include <string>
# include <vector>

class ListenSocket;
class ServerConfig;

class Client
{
	public:
		explicit Client(const ListenSocket& listener);
		~Client();
		int GetFd() const { return (_fd); }
		// poll に渡す fd を足す（今は接続のソケット1つ）。足した数を返す。
		std::size_t AppendPollFds(std::vector<pollfd>& fds) const;
		// 時間切れの処理。false なら切断する。
		bool CheckTimeout(std::time_t now);
		// AppendPollFds で足した分の結果を受け取る。false は通常の切断。通信失敗は例外で通知する。
		bool HandleEvents(const pollfd* entries, std::size_t count);

	private:
		Client(const Client&);
		Client& operator=(const Client&);

		enum State
		{
			Reading,
			SendingThenClose
		};
		bool HandleSocket(short events);
		bool ReadRequest();
		bool WriteResponse();
		void OnParseResult(const ParseResult& result);
		void OnRequestComplete(const HttpRequests& request);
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

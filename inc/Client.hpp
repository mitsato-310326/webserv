#ifndef CLIENT_HPP
# define CLIENT_HPP

# include "HttpRequestsParser.hpp"
# include "HttpResponse.hpp"
# include <cstddef>
# include <ctime>
# include <poll.h>
# include <string>
# include <vector>

class Cgi;
class ListenSocket;
class ServerConfig;

class Client
{
	public:
		explicit Client(const ListenSocket& listener);
		~Client();
		int GetFd() const { return (_fd); }
		// poll に渡す fd を足す。先頭は接続のソケット、CGI 実行中はそのパイプが続く。足した数を返す。
		std::size_t AppendPollFds(std::vector<pollfd>& fds) const;
		// 時間切れの処理。false なら切断する。CGI の時間切れは 504 を返す準備をして true。
		bool CheckTimeout(std::time_t now);
		// AppendPollFds で足した分の結果を受け取る。false は通常の切断。通信失敗は例外で通知する。
		bool HandleEvents(const pollfd* entries, std::size_t count);

	private:
		Client(const Client&);
		Client& operator=(const Client&);

		enum State
		{
			Reading,
			RunningCgi,
			SendingThenClose
		};
		bool HandleSocket(short events);
		void HandleCgi(const pollfd& entry);
		bool ReadRequest();
		bool WatchDisconnect();
		bool WriteResponse();
		void OnParseResult(const ParseResult& result);
		void OnRequestComplete(const HttpRequests& request);
		void StartCgi(const HttpRequests& request, const std::string& scriptPath, const std::string& interpreter);
		void FinishCgi(const HttpResponse& response);
		void PrepareResponse(const HttpResponse& response);

		std::string _buffer;
		std::string _response;
		HttpRequestsParser _parser;
		std::size_t _sent;
		State _state;
		std::time_t _lastActivity;
		const ServerConfig* _server; // 受け付けた窓口の担当。EventLoop が持つ設定を指す
		Cgi* _cgi;                   // RunningCgi の間だけ持つ
		int _fd;
};

#endif

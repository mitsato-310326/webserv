#ifndef CLIENT_HPP
# define CLIENT_HPP

# include "Cgi.hpp"
# include "HttpRequestsParser.hpp"
# include "HttpResponse.hpp"
# include <cstddef>
# include <ctime>
# include <memory>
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
		// poll に渡す fd（ソケット＋CGI のパイプ最大 2 本）を足す。足した数を返す。
		std::size_t AppendPollFds(std::vector<pollfd>& fds) const;
		// パイプ全閉後に CGI 子プロセスの終了回収を待っている間は短い poll 待ちにする。
		bool NeedsFastPoll() const;
		// 時間切れと CGI 完了の確認。false なら切断する。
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
			Sending
		};
		bool HandleSocket(short events);
		void HandleCgiEvents(const pollfd* entries, std::size_t count);
		void TryFinishCgi();
		bool ReadRequest();
		bool WriteResponse();
		void OnParseResult(const ParseResult& result);
		void OnRequestComplete(const HttpRequests& request);
		void PrepareResponse(HttpResponse response, bool closeConnection);
		void ResetForNextRequest();

		std::string _buffer;
		std::string _response;
		HttpRequestsParser _parser;
		std::auto_ptr<Cgi> _cgi;
		std::size_t _sent;
		State _state;
		bool _closeAfterSend;
		std::time_t _lastActivity;
		const ListenSocket* _listener;
		const ServerConfig* _server; // EventLoop が持つ設定を指す
		int _fd;
};

#endif

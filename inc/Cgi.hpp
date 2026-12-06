#ifndef CGI_HPP
# define CGI_HPP

# include "HttpRequests.hpp"
# include "HttpResponse.hpp"
# include <ctime>
# include <string>
# include <sys/types.h>

// CGI を1回実行する。poll は呼ばない。read / write は OnWritable / OnReadable の中で1回ずつだけ行う。
// いつ呼ぶかはイベントループ（Client）が決める。受け渡しの形は issue #8 を参照。
class Cgi
{
	public:
		Cgi(const HttpRequests& request, const std::string& scriptPath, const std::string& interpreter);
		~Cgi();

		void Start();                         // pipe + fork + execve。失敗したら例外
		int InputFd() const { return (_inputFd); }    // 本文を書くパイプ（書き終えたら -1）
		int OutputFd() const { return (_outputFd); }  // 出力を読むパイプ（EOF なら -1）
		bool OnWritable();                    // まだ書く本文が残っていれば true
		bool OnReadable();                    // まだ出力が続きそうなら true
		bool IsTimedOut(std::time_t now) const;
		void Kill();
		HttpResponse BuildResponse() const;   // 出力を HTTP の返事に組み立て直す。壊れていれば HttpError(502)

	private:
		Cgi(const Cgi&);
		Cgi& operator=(const Cgi&);
		void CloseInput();
		void CloseOutput();
		void Reap();

		HttpRequests _request;
		std::string _scriptPath;
		std::string _interpreter;
		std::string _output;
		std::size_t _written;
		std::time_t _startedAt;
		pid_t _pid;
		int _inputFd;
		int _outputFd;
};

#endif

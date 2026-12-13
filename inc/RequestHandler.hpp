#ifndef REQUEST_HANDLER_HPP
# define REQUEST_HANDLER_HPP

# include "HttpRequests.hpp"
# include "HttpResponse.hpp"
# include <string>

class ServerConfig;

// RequestHandler が決めた「次にすること」。すぐ返事を返すか、CGI を起動するか。
struct HandlerResult
{
	enum Kind
	{
		Respond,
		RunCgi
	};

	Kind kind;
	HttpResponse response;    // Respond のとき送る返事
	std::string scriptPath;   // RunCgi のとき実行するスクリプト（root からの場所）
	std::string scriptName;   // URL 上のスクリプトパス（SCRIPT_NAME 用）
	std::string pathInfo;     // スクリプト名に続く URL パス
	std::string interpreter;  // RunCgi のとき使うプログラム（cgi_path の値）

	HandlerResult() : kind(Respond) {}
};

// 完成したリクエストから、次にすることを決める。
// 入口のチェック（505・301・405・413）と CGI の判断はここで行う。
class RequestHandler
{
	public:
		static HandlerResult Handle(const HttpRequests& request, const ServerConfig& server);

	private:
		RequestHandler();
};

#endif

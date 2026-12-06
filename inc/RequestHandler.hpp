#ifndef REQUEST_HANDLER_HPP
# define REQUEST_HANDLER_HPP

# include "HttpRequests.hpp"
# include "HttpResponse.hpp"

class ServerConfig;

// 完成したリクエストから、返す HttpResponse を決める。
// いまは仮の実装で、静的ファイル・POST・DELETE・CGI はここに足していく。
class RequestHandler
{
	public:
		static HttpResponse Handle(const HttpRequests& request, const ServerConfig& server);

	private:
		RequestHandler();
};

#endif

#ifndef METHODS_HPP
# define METHODS_HPP

# include "HttpRequests.hpp"
# include "HttpResponse.hpp"
# include <string>

class LocationConfig;
class ServerConfig;

// メソッドの処理に渡す材料。RequestHandler が入口のチェック（505・301・405・413・CGI）を終えてから作る。
struct RequestContext
{
	const HttpRequests& request;
	std::string path;                // "." や ".." を整理した後のパス
	const ServerConfig& server;
	const LocationConfig* location;  // 当てはまる location（なければ NULL）
};

// それぞれ src/methods/Get.cpp・Post.cpp・Delete.cpp。エラーは HttpError を投げる。
HttpResponse HandleGet(const RequestContext& context);
HttpResponse HandlePost(const RequestContext& context);
HttpResponse HandleDelete(const RequestContext& context);

#endif

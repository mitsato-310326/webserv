#ifndef RESPONSE_HELPERS_HPP
# define RESPONSE_HELPERS_HPP

# include "HttpResponse.hpp"
# include <string>

class ServerConfig;

// 設定の error_page があればそのファイルを、なければ自前の HTML を本文にする。
// server が NULL（どのサーバーか決まる前のエラー）のときは自前の HTML だけを使う。
HttpResponse MakeErrorResponse(int status, const ServerConfig* server);

// 拡張子から Content-Type を決める。わからなければ application/octet-stream。
std::string MimeType(const std::string& path);

#endif

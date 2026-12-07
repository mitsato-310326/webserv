#ifndef RESPONSE_HELPERS_HPP
# define RESPONSE_HELPERS_HPP

# include "HttpResponse.hpp"
# include <string>

class LocationConfig;
class ServerConfig;

// 設定の error_page があればそのファイルを、なければ自前の HTML を本文にする。
// server が NULL（どのサーバーか決まる前のエラー）のときは自前の HTML だけを使う。
HttpResponse MakeErrorResponse(int status, const ServerConfig* server);

// 拡張子から Content-Type を決める。わからなければ application/octet-stream。
std::string MimeType(const std::string& path);

// location の root、なければ server の root。どちらもなければ HttpError(404)。
const std::string& RootFor(const ServerConfig& server, const LocationConfig* location);

// 大文字小文字を区別せずに比べる（ヘッダー名用）。
bool EqualsIgnoreCase(const std::string& a, const std::string& b);

// std::find_if で、名前が一致するヘッダーを探すための関数オブジェクト。
struct HeaderNamed
{
	explicit HeaderNamed(const std::string& name) : name(name) {}
	bool operator()(const HttpHeader& header) const { return (EqualsIgnoreCase(header.name, name)); }
	std::string name;
};

// HTML に文字として入れるため、& < > " ' を置き換える。
std::string EscapeHtml(const std::string& text);

#endif

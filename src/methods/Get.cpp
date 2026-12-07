#include "Methods.hpp"
#include "ResponseHelpers.hpp"
#include "config_parser/ServerConfig.hpp"

// GET（ファイルを返す）を実装するまでの仮の返事。受け取った内容をそのまま見せる。
HttpResponse HandleGet(const RequestContext& context)
{
	const LocationConfig* location = context.location;
	HttpResponse response(200);
	response.SetBody("<!DOCTYPE html>\n<html>\n<body>\n<h1>webserv</h1>\n<p>"
		+ EscapeHtml(context.request.method) + " " + EscapeHtml(context.request.path) + "</p>\n<p>location: "
		+ EscapeHtml(location ? location->getPath() : "(none)") + "</p>\n<p>root: "
		+ EscapeHtml(location && !location->getRoot().empty() ? location->getRoot() : context.server.getRoot())
		+ "</p>\n</body>\n</html>\n", "text/html");
	return (response);
}

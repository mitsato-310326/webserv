#include "RequestHandler.hpp"
#include "ResponseHelpers.hpp"
#include "config_parser/ServerConfig.hpp"

static const unsigned int SUPPORTED_MAJOR_VERSION = 1;

static std::string EscapeHtml(const std::string& text)
{
	std::string escaped;
	for (std::size_t i = 0; i < text.size(); ++i)
	{
		switch (text[i])
		{
			case '&': escaped += "&amp;"; break;
			case '<': escaped += "&lt;"; break;
			case '>': escaped += "&gt;"; break;
			case '"': escaped += "&quot;"; break;
			default: escaped += text[i];
		}
	}
	return (escaped);
}

HttpResponse RequestHandler::Handle(const HttpRequests& request, const ServerConfig& server)
{
	if (request.versionMajor != SUPPORTED_MAJOR_VERSION)
		return (MakeErrorResponse(505, &server));

	// 仮の返事: 受け取ったメソッドとパス、担当した server の root を見せる。
	HttpResponse response(200);
	response.SetBody("<!DOCTYPE html>\n<html>\n<body>\n<h1>webserv</h1>\n<p>"
		+ EscapeHtml(request.method) + " " + EscapeHtml(request.path) + "</p>\n<p>root: "
		+ EscapeHtml(server.getRoot()) + "</p>\n</body>\n</html>\n",
		"text/html");
	return (response);
}

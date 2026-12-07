#include "ResponseHelpers.hpp"
#include "HttpError.hpp"
#include "config_parser/ServerConfig.hpp"
#include <algorithm>
#include <cctype>
#include <fstream>
#include <iterator>
#include <map>
#include <sstream>

static const char* const HTML_TYPE = "text/html";

static std::string DefaultErrorPage(int status)
{
	std::ostringstream title;
	title << status << ' ' << HttpResponse::ReasonPhrase(status);
	return ("<!DOCTYPE html>\n<html>\n<head><title>" + title.str() + "</title></head>\n"
		"<body>\n<h1>" + title.str() + "</h1>\n<hr>\n<p>webserv</p>\n</body>\n</html>\n");
}

// error_page のパスは、サーバーの root からの場所として読む（例: root ./www と /404.html → ./www/404.html）。
static bool ReadErrorPage(const ServerConfig& server, int status, std::string& body)
{
	const std::map<int, std::string>& pages = server.getErrorPages();
	const std::map<int, std::string>::const_iterator found = pages.find(status);
	if (found == pages.end() || server.getRoot().empty())
		return (false);
	std::ifstream file((server.getRoot() + found->second).c_str(), std::ios::in | std::ios::binary);
	if (!file.is_open())
		return (false);
	body.assign(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
	return (!file.bad());
}

HttpResponse MakeErrorResponse(int status, const ServerConfig* server)
{
	HttpResponse response(status);
	std::string body;
	if (server && ReadErrorPage(*server, status, body))
		response.SetBody(body, MimeType(server->getErrorPages().find(status)->second));
	else
		response.SetBody(DefaultErrorPage(status), HTML_TYPE);
	return (response);
}

// root が設定されていなければ、配るものがないので 404。
// （空のまま "/index.html" とつなぐと、パソコンのルート "/" から配ってしまうため）
const std::string& RootFor(const ServerConfig& server, const LocationConfig* location)
{
	if (location && !location->getRoot().empty())
		return (location->getRoot());
	if (server.getRoot().empty())
		throw HttpError(404);
	return (server.getRoot());
}

static char ToLowerChar(char c)
{
	return (static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
}

static bool SameCharIgnoreCase(char a, char b)
{
	return (ToLowerChar(a) == ToLowerChar(b));
}

bool EqualsIgnoreCase(const std::string& a, const std::string& b)
{
	return (a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), SameCharIgnoreCase));
}

static std::map<std::string, std::string> BuildMimeTypes()
{
	std::map<std::string, std::string> types;
	types["html"] = "text/html";
	types["htm"] = "text/html";
	types["css"] = "text/css";
	types["js"] = "text/javascript";
	types["json"] = "application/json";
	types["txt"] = "text/plain";
	types["png"] = "image/png";
	types["jpg"] = "image/jpeg";
	types["jpeg"] = "image/jpeg";
	types["gif"] = "image/gif";
	types["svg"] = "image/svg+xml";
	types["ico"] = "image/x-icon";
	types["webp"] = "image/webp";
	types["pdf"] = "application/pdf";
	types["mp4"] = "video/mp4";
	types["mp3"] = "audio/mpeg";
	types["wav"] = "audio/wav";
	types["zip"] = "application/zip";
	return (types);
}

std::string MimeType(const std::string& path)
{
	static const std::map<std::string, std::string> types = BuildMimeTypes();
	static const std::string unknown = "application/octet-stream";
	const std::string::size_type dot = path.rfind('.');
	const std::string::size_type slash = path.rfind('/');
	if (dot == std::string::npos || (slash != std::string::npos && dot < slash))
		return (unknown);
	std::string extension = path.substr(dot + 1);
	std::transform(extension.begin(), extension.end(), extension.begin(), ToLowerChar);
	const std::map<std::string, std::string>::const_iterator found = types.find(extension);
	return (found == types.end() ? unknown : found->second);
}

std::string EscapeHtml(const std::string& text)
{
	std::string escaped;
	for (std::string::const_iterator it = text.begin(); it != text.end(); ++it)
	{
		switch (*it)
		{
			case '&': escaped += "&amp;"; break;
			case '<': escaped += "&lt;"; break;
			case '>': escaped += "&gt;"; break;
			case '"': escaped += "&quot;"; break;
			case '\'': escaped += "&#39;"; break;
			default: escaped += *it;
		}
	}
	return (escaped);
}

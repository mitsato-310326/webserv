#include "ResponseHelpers.hpp"
#include "config_parser/ServerConfig.hpp"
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

std::string MimeType(const std::string& path)
{
	static const char* const table[][2] = {
		{"html", "text/html"}, {"htm", "text/html"}, {"css", "text/css"},
		{"js", "text/javascript"}, {"json", "application/json"}, {"txt", "text/plain"},
		{"png", "image/png"}, {"jpg", "image/jpeg"}, {"jpeg", "image/jpeg"},
		{"gif", "image/gif"}, {"svg", "image/svg+xml"}, {"ico", "image/x-icon"},
		{"webp", "image/webp"}, {"pdf", "application/pdf"}, {"mp4", "video/mp4"},
		{"mp3", "audio/mpeg"}, {"wav", "audio/wav"}, {"zip", "application/zip"}
	};
	const std::string::size_type dot = path.rfind('.');
	const std::string::size_type slash = path.rfind('/');
	if (dot == std::string::npos || (slash != std::string::npos && dot < slash))
		return ("application/octet-stream");
	std::string extension = path.substr(dot + 1);
	for (std::size_t i = 0; i < extension.size(); ++i)
		extension[i] = std::tolower(static_cast<unsigned char>(extension[i]));
	for (std::size_t i = 0; i < sizeof(table) / sizeof(table[0]); ++i)
	{
		if (extension == table[i][0])
			return (table[i][1]);
	}
	return ("application/octet-stream");
}

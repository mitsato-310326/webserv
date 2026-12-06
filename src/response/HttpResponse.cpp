#include "HttpResponse.hpp"
#include <cctype>
#include <sstream>

static const char* const CRLF = "\r\n";
static const char* const HTTP_VERSION = "HTTP/1.1";

static bool SameName(const std::string& a, const std::string& b)
{
	if (a.size() != b.size())
		return (false);
	for (std::size_t i = 0; i < a.size(); ++i)
	{
		if (std::tolower(static_cast<unsigned char>(a[i])) != std::tolower(static_cast<unsigned char>(b[i])))
			return (false);
	}
	return (true);
}

// 1xx・204・304 は本文を持てないので Content-Length も付けない。
static bool MayHaveBody(int status)
{
	return (status >= 200 && status != 204 && status != 304);
}

HttpResponse::HttpResponse() : _status(200), _close(true)
{
}

HttpResponse::HttpResponse(int status) : _status(status), _close(true)
{
}

void HttpResponse::SetStatus(int status)
{
	_status = status;
}

void HttpResponse::SetHeader(const std::string& name, const std::string& value)
{
	for (std::size_t i = 0; i < _headers.size(); ++i)
	{
		if (SameName(_headers[i].name, name))
		{
			_headers[i].value = value;
			return;
		}
	}
	HttpHeader header;
	header.name = name;
	header.value = value;
	_headers.push_back(header);
}

void HttpResponse::SetBody(const std::string& body, const std::string& contentType)
{
	_body = body;
	SetHeader("Content-Type", contentType);
}

void HttpResponse::SetCloseConnection(bool close)
{
	_close = close;
}

std::string HttpResponse::Serialize() const
{
	std::ostringstream out;
	out << HTTP_VERSION << ' ' << _status << ' ' << ReasonPhrase(_status) << CRLF;
	for (std::size_t i = 0; i < _headers.size(); ++i)
	{
		// 自動で付けるヘッダーは、手で設定されていても二重にしない。
		if (SameName(_headers[i].name, "Content-Length") || SameName(_headers[i].name, "Connection"))
			continue;
		if (!MayHaveBody(_status) && SameName(_headers[i].name, "Content-Type"))
			continue;
		out << _headers[i].name << ": " << _headers[i].value << CRLF;
	}
	if (MayHaveBody(_status))
		out << "Content-Length: " << _body.size() << CRLF;
	out << "Connection: " << (_close ? "close" : "keep-alive") << CRLF;
	out << CRLF;
	if (MayHaveBody(_status))
		out << _body;
	return (out.str());
}

const char* HttpResponse::ReasonPhrase(int status)
{
	switch (status)
	{
		case 200: return ("OK");
		case 201: return ("Created");
		case 204: return ("No Content");
		case 301: return ("Moved Permanently");
		case 302: return ("Found");
		case 303: return ("See Other");
		case 307: return ("Temporary Redirect");
		case 308: return ("Permanent Redirect");
		case 400: return ("Bad Request");
		case 403: return ("Forbidden");
		case 404: return ("Not Found");
		case 405: return ("Method Not Allowed");
		case 408: return ("Request Timeout");
		case 411: return ("Length Required");
		case 413: return ("Content Too Large");
		case 414: return ("URI Too Long");
		case 431: return ("Request Header Fields Too Large");
		case 500: return ("Internal Server Error");
		case 501: return ("Not Implemented");
		case 502: return ("Bad Gateway");
		case 503: return ("Service Unavailable");
		case 504: return ("Gateway Timeout");
		case 505: return ("HTTP Version Not Supported");
	}
	if (status >= 200 && status < 300)
		return ("OK");
	if (status >= 300 && status < 400)
		return ("Redirect");
	if (status >= 400 && status < 500)
		return ("Client Error");
	return ("Server Error");
}

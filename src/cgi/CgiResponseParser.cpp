#include "CgiResponseParser.hpp"
#include "CgiHeaderValues.hpp"
#include "HttpHeaderParser.hpp"
#include "StringUtils.hpp"
#include <set>

static void ParseHeaders(const std::string& output, std::vector<HttpHeader>& headers,
	std::size_t& bodyStart);
static void ApplyHeaders(const std::vector<HttpHeader>& headers,
	HttpResponse& response, CgiHeaderValues& values);
static std::set<std::string> ConnectionFields(const std::vector<HttpHeader>& headers);
static bool IsSingleHeader(const std::string& name);
static bool IsConnectionHeader(const std::string& name);
static void ApplyHeader(const std::string& upperName, const HttpHeader& header,
	HttpResponse& response, CgiHeaderValues& values);
static bool ParseStatus(const std::string& value, int& status);
static void ApplyBody(const std::string& output, std::size_t bodyStart,
	const CgiHeaderValues& values, HttpResponse& response);

HttpResponse CgiResponseParser::Parse(const std::string& output)
{
	std::vector<HttpHeader> headers;
	std::size_t bodyStart;
	HttpResponse response;
	CgiHeaderValues values;
	ParseHeaders(output, headers, bodyStart);
	ApplyHeaders(headers, response, values);
	ApplyBody(output, bodyStart, values, response);
	return (response);
}

static void ParseHeaders(const std::string& output, std::vector<HttpHeader>& headers,
	std::size_t& bodyStart)
{
	std::size_t start = 0;
	std::size_t newline;
	while (FindSubstring(output, "\n", newline, start))
	{
		std::size_t end = newline;
		if (end > start && output[end - 1] == '\r')
			--end;
		if (end == start)
		{
			if (headers.empty())
				throw CgiResponseParser::ParseError("CGI response has no headers");
			bodyStart = newline + 1;
			return;
		}
		HttpHeader header;
		if (!ParseHttpHeaderField(output.substr(start, end - start), header))
			throw CgiResponseParser::ParseError("Invalid CGI header line");
		headers.push_back(header);
		start = newline + 1;
	}
	throw CgiResponseParser::ParseError("Missing CGI header terminator");
}

static void ApplyHeaders(const std::vector<HttpHeader>& headers,
	HttpResponse& response, CgiHeaderValues& values)
{
	const std::set<std::string> connectionFields = ConnectionFields(headers);
	for (std::size_t i = 0; i < headers.size(); ++i)
	{
		const HttpHeader& header = headers[i];
		const std::string upperName = toUpper(header.name);
		if (IsSingleHeader(upperName))
		{
			if (!values.seen.insert(upperName).second)
				throw CgiResponseParser::ParseError("Duplicate CGI header: " + upperName);
		}
		else if (IsConnectionHeader(upperName) || connectionFields.count(upperName))
			continue;
		ApplyHeader(upperName, header, response, values);
	}
}

static std::set<std::string> ConnectionFields(const std::vector<HttpHeader>& headers)
{
	std::set<std::string> connectionFields;
	for (std::size_t i = 0; i < headers.size(); ++i)
	{
		if (toUpper(headers[i].name) != "CONNECTION")
			continue;
		const std::vector<std::string> fields = csplit(headers[i].value, ',');
		for (std::size_t j = 0; j < fields.size(); ++j)
			connectionFields.insert(toUpper(strtrim(fields[j], " \t")));
	}

	return (connectionFields);
}

static bool IsSingleHeader(const std::string& name)
{
	return (name == "STATUS" || name == "CONTENT-TYPE" || name == "LOCATION"
		|| name == "CONTENT-LENGTH");
}

static bool IsConnectionHeader(const std::string& name)
{
	return (name == "CONNECTION" || name == "KEEP-ALIVE" || name == "TRANSFER-ENCODING"
		|| name == "TE" || name == "TRAILER" || name == "UPGRADE"
		|| name == "PROXY-CONNECTION" || name == "PROXY-AUTHENTICATE"
		|| name == "PROXY-AUTHORIZATION");
}

static void ApplyHeader(const std::string& upperName, const HttpHeader& header,
	HttpResponse& response, CgiHeaderValues& values)
{
	if (upperName == "STATUS")
	{
		int status;
		if (!ParseStatus(header.value, status))
			throw CgiResponseParser::ParseError("Invalid CGI Status");
		values.status = status;
		response.SetStatus(status);
	}
	else if (upperName == "CONTENT-TYPE")
	{
		if (header.value.empty())
			throw CgiResponseParser::ParseError("Empty CGI Content-Type");
		values.contentType = header.value;
	}
	else if (upperName == "LOCATION")
	{
		if (header.value.empty())
			throw CgiResponseParser::ParseError("Empty CGI Location");
		values.location = header.value;
		response.SetHeader("Location", values.location);
	}
	else if (upperName == "CONTENT-LENGTH")
	{
		if (!ParseUnsignedDecimal(header.value, values.contentLength))
			throw CgiResponseParser::ParseError("Invalid CGI Content-Length");
	}
	else
		response.AddHeader(header.name, header.value);
}

static bool ParseStatus(const std::string& value, int& status)
{
	std::size_t code;
	if (value.size() < 3 || (value.size() > 3 && value[3] != ' ')
		|| !ParseUnsignedDecimal(value.substr(0, 3), code) || code < 200 || code > 599)
		return (false);
	status = static_cast<int>(code);
	return (true);
}

static bool IsRedirectStatus(int status)
{
	return (status >= 300 && status < 400);
}

static bool IsAbsoluteUri(const std::string& uri)
{
	return (!uri.empty() && uri[0] != '/' && uri.find(':') != std::string::npos);
}

static void ApplyBody(const std::string& output, std::size_t bodyStart,
	const CgiHeaderValues& values, HttpResponse& response)
{
	const std::size_t bodySize = output.size() - bodyStart;
	if (values.seen.count("CONTENT-LENGTH") && values.contentLength != bodySize)
		throw CgiResponseParser::ParseError("CGI Content-Length does not match the body");
	if (values.contentType.empty())
	{
		if (bodySize != 0)
			throw CgiResponseParser::ParseError("CGI response with body requires Content-Type");
		if (values.status == 204 || values.status == 304)
			return;
		if (!values.location.empty())
		{
			if (!values.seen.count("STATUS"))
			{
				// A Location-only local redirect requires dispatch through RequestHandler.
				if (!IsAbsoluteUri(values.location))
					throw CgiResponseParser::ParseError("Unsupported local CGI redirect");
				response.SetStatus(302);
				return;
			}
			if (IsRedirectStatus(values.status))
				return;
		}
		throw CgiResponseParser::ParseError("Invalid CGI response without Content-Type");
	}
	response.SetBody(output.substr(bodyStart), values.contentType);
}

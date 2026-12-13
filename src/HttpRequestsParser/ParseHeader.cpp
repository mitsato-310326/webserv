#include "HttpRequestsParser.hpp"
#include "HttpHeaderParser.hpp"

void HttpRequestsParser::ParseHeader(const std::string& buffer)
{
	while (true)
	{
		const std::string line = ExtractLine(buffer);
		if (_result.status == NeedMoreData)
			return;
		if (line == HEADERSEND)
		{
			if (_request.host.empty())
				throw RequestHeaderException();
			return;
		}
		const HttpHeader header = ParseHeaderLine(line);
		ApplyHeaderValue(header);
		_request.headers.push_back(header);
	}
}

HttpHeader HttpRequestsParser::ParseHeaderLine(const std::string& line)
{
	HttpHeader header;
	if (!ParseHttpHeaderField(StripTrailingCRLF(line), header))
		throw RequestHeaderException();
	header.name = toUpper(header.name);
	return (header);
}

void HttpRequestsParser::ApplyHeaderValue(const HttpHeader& header)
{
	if (header.name == HOST)
		ParseHostValue(header.value);
	else if (header.name == CONTENTLENGTH)
		ParseContentLengthValue(header.value);
	else if (header.name == TRANSFERENCODING)
		ParseTransferEncodingValue(header.value);
}

void HttpRequestsParser::ParseTrailer(const std::string& buffer)
{
	while (true)
	{
		const std::string line = ExtractLine(buffer);
		if (_result.status == NeedMoreData || line == CLEF)
			return;
		ParseHeaderLine(line);
	}
}

const HttpRequests& HttpRequestsParser::GetRequest() const
{
	return (_request);
}

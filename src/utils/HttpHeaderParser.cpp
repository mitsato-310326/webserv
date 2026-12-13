#include "HttpHeaderParser.hpp"
#include "HttpRequests.hpp"
#include "StringUtils.hpp"

bool ParseHttpHeaderField(const std::string& line, HttpHeader& header)
{
	const std::pair<std::string, std::string> field =
		SplitAtFirst(line, ':');
	if (!ContainsOnly(field.first, TOKEN_CHARS))
		return (false);
	if (field.second.find_first_of(FORBIDDEN_HEADER_VALUE_CHARS, 0,
			sizeof(FORBIDDEN_HEADER_VALUE_CHARS) - 1) != std::string::npos)
		return (false);

	header.name = field.first;
	header.value = strtrim(field.second, " \t");
	return (true);
}

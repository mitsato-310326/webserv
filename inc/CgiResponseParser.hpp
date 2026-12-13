#ifndef CGI_RESPONSE_PARSER_HPP
# define CGI_RESPONSE_PARSER_HPP

# include "HttpResponse.hpp"
# include <stdexcept>

class CgiResponseParser
{
	public:
		class ParseError : public std::runtime_error
		{
			public:
				explicit ParseError(const std::string& message) : std::runtime_error(message) {}
		};

		// Parse stdout after the CGI pipe reaches EOF. Invalid output throws ParseError.
		static HttpResponse Parse(const std::string& output);
};

#endif

#ifndef HTTP_HEADER_PARSER_HPP
# define HTTP_HEADER_PARSER_HPP

# include <string>

struct HttpHeader;

// The input is one header line without its line ending.
bool ParseHttpHeaderField(const std::string& line, HttpHeader& header);

#endif

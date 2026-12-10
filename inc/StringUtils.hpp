#ifndef STRING_UTILS_HPP
# define STRING_UTILS_HPP

# include "HttpRequests.hpp"
# include <string>
# include <vector>
# include <sstream>
# include <iostream>

# define NUMBER "0123456789"
# define HEX NUMBER"ABCDEF""abcdef"
# define ALPHABET "ABCDEFGHIJKLMNOPQRSTUVWXYZ""abcdefghijklmnopqrstuvwxyz"
# define ALNUM ALPHABET"0123456789"
# define TOKEN_CHARS ALNUM"!#$%&'*+-.^_`|~"
# define PATH_CHARS ALNUM"-._~!$&'()*+,;=:@/%"
# define QUERY_CHARS PATH_CHARS"?"
# define FORBIDDEN_HEADER_VALUE_CHARS "\x00\x01\x02\x03\x04\x05\x06\x07\x08\x0A\x0B\x0C\x0D\x0E\x0F\x10\x11\x12\x13\x14\x15\x16\x17\x18\x19\x1A\x1B\x1C\x1D\x1E\x1F\x7F"

std::vector<std::string>	split(const std::string& text);
bool					    ContainsOnly(const std::string& text, const std::string allowed);
std::string					toUpper(const std::string &text);
std::vector<std::string> 	csplit(const std::string& text, char c);
std::pair<std::string, std::string> SplitAtFirst(const std::string& text, char c);
bool ParseUnsignedDecimal(const std::string& value, std::size_t& number);
bool FindSubstring(const std::string& text, const std::string& needle,
    std::string::size_type& position, std::string::size_type start = 0);
std::pair<std::string, std::string> SplitAt(const std::string& text,
    std::string::size_type position);
// A missing or empty match leaves the whole text in the first part.
std::pair<std::string, std::string> SplitAfter(const std::string& text,
    const std::string& needle, std::string::size_type start = 0);
std::string					 strtrim(const std::string& text, const std::string& charset);
std::string 				SearchInHeader(const std::vector<HttpHeader>& headers, const std::string& key);

#endif

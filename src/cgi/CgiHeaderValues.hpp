#ifndef CGI_HEADER_VALUES_HPP
# define CGI_HEADER_VALUES_HPP

# include <cstddef>
# include <set>
# include <string>

struct CgiHeaderValues
{
	std::set<std::string> seen;
	std::string contentType;
	std::string location;
	std::size_t contentLength;

	CgiHeaderValues() : contentLength(0) {}
};

#endif

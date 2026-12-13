#ifndef CGI_HEADER_VALUES_HPP
# define CGI_HEADER_VALUES_HPP

# include <cstddef>
# include <set>
# include <string>

struct CgiHeaderValues
{
	std::set<std::string> seen;
	int status;
	std::string contentType;
	std::string location;
	std::size_t contentLength;

	CgiHeaderValues() : status(200), contentLength(0) {}
};

#endif

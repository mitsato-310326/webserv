#ifndef CONFIGPARSEEXCEPTION_HPP
#define CONFIGPARSEEXCEPTION_HPP

#include <exception>
#include <string>

class ConfigParseException : public std::exception
{
	private:
		std::string message;

	public:
		ConfigParseException(const std::string &msg) : message(msg) {}
		virtual const char *what() const throw() { return message.c_str(); }
		virtual ~ConfigParseException() throw() {}
};

#endif

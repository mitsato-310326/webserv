#ifndef SERVERERROR_HPP
# define SERVERERROR_HPP

# include <cstring>
# include <stdexcept>
# include <string>

class ServerError : public std::runtime_error
{
	public:
		explicit ServerError(const char* message) : std::runtime_error(message) {}

		ServerError(const char* operation, int errorNumber)
			: std::runtime_error(std::string(operation) + ": " + std::strerror(errorNumber))
		{
		}
};

// この接続だけを破棄すれば、イベントループは継続できる。
class ConnectionError : public std::runtime_error
{
	public:
		explicit ConnectionError(const char* message) : std::runtime_error(message) {}
};

#endif

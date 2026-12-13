#ifndef CGI_HPP
# define CGI_HPP

# include "HttpResponse.hpp"
# include <ctime>
# include <sys/types.h>

struct HandlerResult;

class Cgi
{
	public:
		Cgi();
		~Cgi();

		void Start(const HttpRequests& request, const HandlerResult& target, unsigned short serverPort = 0);
		int InputFd() const;
		int OutputFd() const;

		// Call only when the event loop reports readiness for the corresponding fd.
		void OnWritable();
		void OnReadable();
		void CloseInput();

		// Check after handling pipe events and on loop ticks. This never waits for the child.
		bool IsComplete();
		bool IsTimedOut(std::time_t now, double timeoutSeconds) const;
		void Kill();
		HttpResponse BuildResponse() const;

	private:
		Cgi(const Cgi&);
		Cgi& operator=(const Cgi&);

		pid_t _pid;
		int _inputFd;
		int _outputFd;
		int _status;
		bool _finished;
		bool _cancelled;
		std::time_t _startedAt;
		std::string _body;
		std::size_t _written;
		std::string _output;
};

#endif

#ifndef HTTP_ERROR_HPP
# define HTTP_ERROR_HPP

# include "HttpRequests.hpp"
# include <exception>
# include <string>
# include <vector>

// 返事を作る途中で「この番号のエラーページを返す」と決まったときに投げる。
// RequestHandler::Handle が受け止めて、エラーページ（error_page か自前の HTML）に変える。
class HttpError : public std::exception
{
	public:
		explicit HttpError(int status) : _status(status) {}
		// 405 の Allow のように、エラーページに足すヘッダーがあるとき
		HttpError(int status, const std::string& headerName, const std::string& headerValue) : _status(status)
		{
			HttpHeader header;
			header.name = headerName;
			header.value = headerValue;
			_headers.push_back(header);
		}
		virtual ~HttpError() throw() {}
		virtual const char* what() const throw() { return ("http error"); }

		int Status() const { return (_status); }
		const std::vector<HttpHeader>& Headers() const { return (_headers); }

	private:
		int _status;
		std::vector<HttpHeader> _headers;
};

#endif

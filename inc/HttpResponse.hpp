#ifndef HTTP_RESPONSE_HPP
# define HTTP_RESPONSE_HPP

# include "HttpRequests.hpp"
# include <string>
# include <vector>

// 返事の中身を持ち、送る文字列に組み立てる。何番を返すかは呼び出し側が決める。
class HttpResponse
{
	public:
		HttpResponse();
		explicit HttpResponse(int status);

		void SetStatus(int status);
		// 同じ名前（大文字小文字は区別しない）があれば上書きする。
		void SetHeader(const std::string& name, const std::string& value);
		void AddHeader(const std::string& name, const std::string& value);
		void SetBody(const std::string& body, const std::string& contentType);
		void SetCloseConnection(bool close);

		int GetStatus() const { return (_status); }
		const std::string& GetBody() const { return (_body); }
		bool ShouldClose() const { return (_close); }

		// Content-Length と Connection はここで自動的に付ける。
		std::string Serialize() const;

		static const char* ReasonPhrase(int status);

	private:
		int _status;
		std::vector<HttpHeader> _headers;
		std::string _body;
		bool _close;
};

#endif

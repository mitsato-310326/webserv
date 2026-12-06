#ifndef CONFIGPARSER_HPP
#define CONFIGPARSER_HPP

#include <set>
#include <string>
#include <vector>
#include "ConfigParseException.hpp"
#include "ServerConfig.hpp"

class ConfigParser
{
	private:
		// 字句解析の単位。'{' '}' ';' は単独のトークンになる
		struct Token
		{
			std::string text;
			int         line;

			Token(const std::string &tokenText, int tokenLine) : text(tokenText), line(tokenLine) {}
		};

		std::vector<ServerConfig> servers;
		std::vector<Token>        tokens;
		size_t                    pos;

		void tokenize(const std::string &content);
		bool atEnd() const;
		const Token &current() const;
		int lastLine() const;

		void parseServer(std::vector<ServerConfig> &parsed);
		void parseLocation(ServerConfig &server);
		void readDirective(std::string &name, std::vector<std::string> &values, int &lineNum);

		void applyServerDirective(ServerConfig &server, const std::string &name,
			const std::vector<std::string> &values, int lineNum);
		void applyLocationDirective(LocationConfig &location, const std::string &name,
			const std::vector<std::string> &values, int lineNum);
		void parseListen(ServerConfig &server, const std::string &value, int lineNum);

		ConfigParser(const ConfigParser &other);
		ConfigParser &operator=(const ConfigParser &other);

	public:
		ConfigParser();
		~ConfigParser();

		void parse(const std::string &filepath);
		const std::vector<ServerConfig> &getServers() const;
};

#endif

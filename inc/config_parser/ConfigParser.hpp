#ifndef CONFIGPARSER_HPP
#define CONFIGPARSER_HPP

#include <string>
#include <vector>
#include "ConfigParseException.hpp"
#include "ServerConfig.hpp"

class ConfigParser
{
	private:
		std::vector<ServerConfig> servers;

		std::string trim(const std::string &str);
		std::vector<std::string> tokenize(const std::string &line);
		void validateLine(const std::vector<std::string> &tokens, int lineNum);
		void applyServerDirective(ServerConfig &server, const std::string &name,
			const std::vector<std::string> &values, int lineNum);
		void applyLocationDirective(LocationConfig &location, const std::string &name,
			const std::vector<std::string> &values, int lineNum);
		void parseListen(ServerConfig &server, const std::string &value, int lineNum);

	public:
		ConfigParser();
		~ConfigParser();

		void parse(const std::string &filepath);
		const std::vector<ServerConfig> &getServers() const;
};

#endif

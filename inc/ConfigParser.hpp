#ifndef CONFIGPARSER_HPP
#define CONFIGPARSER_HPP

#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <map>
#include <stdexcept>

class ConfigParser
{
	private:
		std::map<std::string, std::string> serverConfig;
		std::vector<std::map<std::string, std::string> > locations;
		bool hasListen;

		void validateDirective(const std::string &directive, const std::string &value);
		void parseBlock(std::istringstream &stream, std::string &line);
		std::vector<std::string> tokenize(const std::string &line);
		std::string trim(const std::string &str);
		void validateLine(const std::vector<std::string> &tokens, const std::string &line, int lineNum);
		void validateDirectiveValue(const std::string &directive, const std::string &value, int lineNum);

	public:
		ConfigParser();
		~ConfigParser();

		void parse(const std::string &filepath);
		const std::map<std::string, std::string> &getServerConfig() const;
		const std::vector<std::map<std::string, std::string> > &getLocations() const;
};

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

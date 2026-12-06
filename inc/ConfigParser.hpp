#ifndef CONFIGPARSER_HPP
#define CONFIGPARSER_HPP

#include <exception>
#include <string>
#include <vector>
#include <map>
#include <set>

class LocationConfig
{
	friend class ConfigParser;

	private:
		std::string                         path;
		std::string                         root;
		std::vector<std::string>            indexFiles;
		std::set<std::string>               allowedMethods;
		bool                                autoindex;
		int                                 redirectCode;
		std::string                         redirectTarget;
		std::string                         uploadDirectory;
		size_t                              maxBodySize;
		std::map<std::string, std::string>  cgiInterpreters;

	public:
		explicit LocationConfig(const std::string &locationPath)
			: path(locationPath), autoindex(false), redirectCode(0), maxBodySize(0) {}

		const std::string &getPath() const { return path; }
		const std::string &getRoot() const { return root; }
		const std::vector<std::string> &getIndexFiles() const { return indexFiles; }
		const std::set<std::string> &getAllowedMethods() const { return allowedMethods; }
		bool getAutoindex() const { return autoindex; }
		int getRedirectCode() const { return redirectCode; }
		const std::string &getRedirectTarget() const { return redirectTarget; }
		const std::string &getUploadDirectory() const { return uploadDirectory; }
		size_t getMaxBodySize() const { return maxBodySize; }
		const std::map<std::string, std::string> &getCgiInterpreters() const { return cgiInterpreters; }
};

class ListenAddress
{
	friend class ConfigParser;

	private:
		std::string     host;
		unsigned short  port;

	public:
		ListenAddress(const std::string &addressHost, unsigned short addressPort)
			: host(addressHost), port(addressPort) {}

		const std::string &getHost() const { return host; }
		unsigned short getPort() const { return port; }
};

class ServerConfig
{
	friend class ConfigParser;

	private:
		std::vector<ListenAddress>      listens;
		std::vector<std::string>        serverNames;
		std::map<int, std::string>      errorPages;
		size_t                          maxBodySize;
		std::string                     root;
		std::vector<std::string>        indexFiles;
		std::vector<LocationConfig>     locations;

	public:
		ServerConfig() : maxBodySize(1048576) {}

		const std::vector<ListenAddress> &getListens() const { return listens; }
		const std::vector<std::string> &getServerNames() const { return serverNames; }
		const std::map<int, std::string> &getErrorPages() const { return errorPages; }
		size_t getMaxBodySize() const { return maxBodySize; }
		const std::string &getRoot() const { return root; }
		const std::vector<std::string> &getIndexFiles() const { return indexFiles; }
		const std::vector<LocationConfig> &getLocations() const { return locations; }
};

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

#ifndef LOCATIONCONFIG_HPP
#define LOCATIONCONFIG_HPP

#include <map>
#include <set>
#include <string>
#include <vector>

class ConfigParser;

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

#endif

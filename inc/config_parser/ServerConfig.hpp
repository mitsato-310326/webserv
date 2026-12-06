#ifndef SERVERCONFIG_HPP
#define SERVERCONFIG_HPP

#include <map>
#include <string>
#include <vector>
#include "ListenAddress.hpp"
#include "LocationConfig.hpp"

class ServerConfig
{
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

		void addListen(const ListenAddress &address) { listens.push_back(address); }
		void addServerNames(const std::vector<std::string> &names)
		{
			serverNames.insert(serverNames.end(), names.begin(), names.end());
		}
		void setErrorPage(int code, const std::string &page) { errorPages[code] = page; }
		void setMaxBodySize(size_t size) { maxBodySize = size; }
		void setRoot(const std::string &path) { root = path; }
		void addIndexFiles(const std::vector<std::string> &files)
		{
			indexFiles.insert(indexFiles.end(), files.begin(), files.end());
		}
		void addLocation(const LocationConfig &location) { locations.push_back(location); }
};

#endif

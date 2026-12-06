#ifndef LOCATIONCONFIG_HPP
#define LOCATIONCONFIG_HPP

#include <map>
#include <set>
#include <string>
#include <vector>

class LocationConfig
{
	private:
		std::string                         modifier;   // "", "=", "~", "~*", "^~"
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
		explicit LocationConfig(const std::string &locationPath, const std::string &matchModifier = "")
			: modifier(matchModifier), path(locationPath), autoindex(false), redirectCode(0), maxBodySize(1048576) {}

		const std::string &getModifier() const { return modifier; }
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

		void setRoot(const std::string &path) { root = path; }
		void addIndexFiles(const std::vector<std::string> &files)
		{
			indexFiles.insert(indexFiles.end(), files.begin(), files.end());
		}
		void addAllowedMethod(const std::string &method) { allowedMethods.insert(method); }
		void setMaxBodySize(size_t size) { maxBodySize = size; }
		void setAutoindex(bool enabled) { autoindex = enabled; }
		void setRedirect(int code, const std::string &target)
		{
			redirectCode = code;
			redirectTarget = target;
		}
		void setUploadDirectory(const std::string &directory) { uploadDirectory = directory; }
		void setCgiInterpreter(const std::string &extension, const std::string &interpreter)
		{
			cgiInterpreters[extension] = interpreter;
		}
};

#endif

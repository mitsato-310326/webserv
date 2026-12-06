#include "config_parser/ConfigDebug.hpp"
#include <map>
#include <set>
#include <sstream>
#include <string>

static std::string indentOf(int depth)
{
	return std::string(depth * 2, ' ');
}

static std::string joinStrings(const std::vector<std::string> &items)
{
	std::string result;
	for (size_t i = 0; i < items.size(); i++)
	{
		if (i > 0)
			result += ", ";
		result += "\"" + items[i] + "\"";
	}
	return result.empty() ? "(none)" : result;
}

static std::string joinSet(const std::set<std::string> &items)
{
	std::vector<std::string> list(items.begin(), items.end());
	return joinStrings(list);
}

static std::string toStr(size_t value)
{
	std::ostringstream oss;
	oss << value;
	return oss.str();
}

static void printLocation(const LocationConfig &loc, int depth, std::ostream &out)
{
	std::string ind = indentOf(depth);
	out << ind << "location ";
	if (!loc.getModifier().empty())
		out << loc.getModifier() << " ";
	out << "\"" << loc.getPath() << "\" {\n";
	out << ind << "  root            : \"" << loc.getRoot() << "\"\n";
	out << ind << "  index           : " << joinStrings(loc.getIndexFiles()) << "\n";
	out << ind << "  allowed_methods : " << joinSet(loc.getAllowedMethods()) << "\n";
	out << ind << "  autoindex       : " << (loc.getAutoindex() ? "on" : "off") << "\n";
	out << ind << "  return          : code=" << loc.getRedirectCode()
		<< " target=\"" << loc.getRedirectTarget() << "\"\n";
	out << ind << "  upload_store    : \"" << loc.getUploadDirectory() << "\"\n";
	out << ind << "  max_body_size   : " << toStr(loc.getMaxBodySize()) << "\n";

	const std::map<std::string, std::string> &cgi = loc.getCgiInterpreters();
	if (cgi.empty())
		out << ind << "  cgi_path        : (none)\n";
	else
	{
		out << ind << "  cgi_path        :\n";
		for (std::map<std::string, std::string>::const_iterator it = cgi.begin(); it != cgi.end(); ++it)
			out << ind << "    " << it->first << " -> \"" << it->second << "\"\n";
	}
	out << ind << "}\n";
}

static void printServer(const ServerConfig &server, int index, std::ostream &out)
{
	out << "server[" << index << "] {\n";
	out << "  listen          :";
	const std::vector<ListenAddress> &listens = server.getListens();
	if (listens.empty())
		out << " (none)";
	for (size_t i = 0; i < listens.size(); i++)
	{
		const std::string &host = listens[i].getHost();
		// IPv6 は [::1]:8080 の形で表示して host と port の区切りを明確にする
		if (host.find(':') != std::string::npos)
			out << " [" << host << "]:" << listens[i].getPort();
		else
			out << " " << host << ":" << listens[i].getPort();
	}
	out << "\n";
	out << "  server_name     : " << joinStrings(server.getServerNames()) << "\n";
	out << "  root            : \"" << server.getRoot() << "\"\n";
	out << "  index           : " << joinStrings(server.getIndexFiles()) << "\n";
	out << "  max_body_size   : " << toStr(server.getMaxBodySize()) << "\n";

	const std::map<int, std::string> &errors = server.getErrorPages();
	if (errors.empty())
		out << "  error_page      : (none)\n";
	else
	{
		out << "  error_page      :\n";
		for (std::map<int, std::string>::const_iterator it = errors.begin(); it != errors.end(); ++it)
			out << "    " << it->first << " -> \"" << it->second << "\"\n";
	}

	const std::vector<LocationConfig> &locations = server.getLocations();
	out << "  locations (" << locations.size() << ")\n";
	for (size_t i = 0; i < locations.size(); i++)
		printLocation(locations[i], 2, out);
	out << "}\n";
}

void printServerConfigs(const std::vector<ServerConfig> &servers, std::ostream &out)
{
	out << "=== ServerConfig dump (" << servers.size() << " server(s)) ===\n";
	for (size_t i = 0; i < servers.size(); i++)
		printServer(servers[i], static_cast<int>(i), out);
	out << "=== end of dump ===\n";
}

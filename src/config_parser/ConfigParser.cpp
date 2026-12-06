#include "config_parser/ConfigParser.hpp"
#include <cctype>
#include <fstream>
#include <sstream>

// std::to_string は C++11 以降なので、C++98 で使える形で数値を文字列にする。
template <typename T>
static std::string toText(T value)
{
	std::ostringstream oss;
	oss << value;
	return oss.str();
}

static std::string where(int lineNum)
{
	return "Line " + toText(lineNum) + ": ";
}

static std::string toLower(const std::string &str)
{
	std::string result = str;
	for (size_t i = 0; i < result.length(); i++)
		result[i] = std::tolower(static_cast<unsigned char>(result[i]));
	return result;
}

static bool isDigits(const std::string &str)
{
	if (str.empty())
		return false;
	for (size_t i = 0; i < str.length(); i++)
	{
		if (!std::isdigit(static_cast<unsigned char>(str[i])))
			return false;
	}
	return true;
}

static long toDecimal(const std::string &digits)
{
	long result = 0;
	for (size_t i = 0; i < digits.length(); i++)
		result = result * 10 + (digits[i] - '0');
	return result;
}

static long parseRangedNumber(const std::string &text, long min, long max, const std::string &label, int lineNum)
{
	if (!isDigits(text))
		throw ConfigParseException(where(lineNum) + "Invalid " + label + " '" + text + "'");
	long value = text.length() > 9 ? max + 1 : toDecimal(text);
	if (value < min || value > max)
		throw ConfigParseException(where(lineNum) + label + " out of range (" + toText(min) + "-"
			+ toText(max) + "): " + text);
	return value;
}

static size_t parseSize(const std::string &text, int lineNum)
{
	size_t digits = 0;
	while (digits < text.length() && std::isdigit(static_cast<unsigned char>(text[digits])))
		digits++;

	if (digits == 0 || digits > 9)
		throw ConfigParseException(where(lineNum) + "client_max_body_size must be a number with optional K/M/G unit, got '" + text + "'");

	size_t value = static_cast<size_t>(toDecimal(text.substr(0, digits)));
	if (digits == text.length())
		return value;

	if (digits + 1 != text.length())
		throw ConfigParseException(where(lineNum) + "Invalid client_max_body_size: '" + text + "'");

	char unit = text[digits];
	if (unit == 'K')
		return value * 1024;
	if (unit == 'M')
		return value * 1024 * 1024;
	if (unit == 'G')
		return value * 1024 * 1024 * 1024;
	throw ConfigParseException(where(lineNum) + "Invalid client_max_body_size unit: '" + text + "'");
}

static bool isValidHttpMethod(const std::string &method)
{
	return method == "GET" || method == "POST" || method == "PUT" || method == "DELETE"
		|| method == "HEAD" || method == "OPTIONS" || method == "PATCH";
}

static std::string locationPath(const std::vector<std::string> &tokens, int lineNum)
{
	if (tokens.size() == 3)
		return tokens[1];
	if (tokens.size() == 4 && (tokens[1] == "=" || tokens[1] == "~" || tokens[1] == "~*" || tokens[1] == "^~"))
		return tokens[2];
	throw ConfigParseException(where(lineNum) + "Invalid location declaration");
}

static std::string cgiExtension(const std::string &path, int lineNum)
{
	if (path.length() < 4 || path.compare(0, 2, "\\.") != 0 || path[path.length() - 1] != '$')
		throw ConfigParseException(where(lineNum) + "cgi_path needs a location like '~ \\.ext$', got '" + path + "'");
	return "." + path.substr(2, path.length() - 3);
}

static void requireCount(const std::string &name, const std::vector<std::string> &values, size_t count, int lineNum)
{
	if (values.size() != count)
		throw ConfigParseException(where(lineNum) + "Directive '" + name + "' expects "
			+ toText(count) + " value(s)");
}

static void requireAtLeast(const std::string &name, const std::vector<std::string> &values, size_t count, int lineNum)
{
	if (values.size() < count)
		throw ConfigParseException(where(lineNum) + "Directive '" + name + "' expects at least "
			+ toText(count) + " value(s)");
}

ConfigParser::ConfigParser()
{
}

ConfigParser::~ConfigParser()
{
}

std::string ConfigParser::trim(const std::string &str)
{
	size_t start = 0;
	while (start < str.length() && std::isspace(static_cast<unsigned char>(str[start])))
		start++;
	if (start == str.length())
		return "";
	size_t end = str.length() - 1;
	while (end > start && std::isspace(static_cast<unsigned char>(str[end])))
		end--;
	return str.substr(start, end - start + 1);
}

std::vector<std::string> ConfigParser::tokenize(const std::string &line)
{
	std::vector<std::string> tokens;
	std::istringstream iss(line);
	std::string token;
	while (iss >> token)
		tokens.push_back(token);
	return tokens;
}

void ConfigParser::validateLine(const std::vector<std::string> &tokens, int lineNum)
{
	if (tokens.size() == 1 && tokens[0] == "}")
		return;

	const std::string &first = tokens[0];
	if (first != toLower(first))
		throw ConfigParseException(where(lineNum) + "Directive '" + first + "' must be lowercase");

	char last_char = tokens.back()[tokens.back().length() - 1];
	if (last_char == '{')
	{
		if (tokens.size() < 2)
			throw ConfigParseException(where(lineNum) + "Block declaration incomplete");
		if (first == "location" && tokens.size() < 3)
			throw ConfigParseException(where(lineNum) + "location block must have a path");
		return;
	}

	if (last_char != ';')
		throw ConfigParseException(where(lineNum) + "Missing semicolon at end of directive");

	if (tokens.size() < 2)
	{
		std::string name = first.substr(0, first.length() - 1);
		throw ConfigParseException(where(lineNum) + "Directive '" + name + "' has no value");
	}
}

void ConfigParser::parseListen(ServerConfig &server, const std::string &value, int lineNum)
{
	std::string host;
	std::string portText = value;

	if (value[0] == '[')
	{
		size_t close = value.find(']');
		if (close == std::string::npos || close + 1 >= value.length() || value[close + 1] != ':')
			throw ConfigParseException(where(lineNum) + "Invalid listen address '" + value + "'");
		host = value.substr(1, close - 1);
		portText = value.substr(close + 2);
	}
	else if (value.find(':') != std::string::npos)
	{
		size_t colon = value.rfind(':');
		host = value.substr(0, colon);
		portText = value.substr(colon + 1);
	}

	unsigned short port = static_cast<unsigned short>(parseRangedNumber(portText, 0, 65535, "port number", lineNum));
	if (host.empty())
		host = "0.0.0.0";

	for (size_t i = 0; i < server.listens.size(); i++)
	{
		if (server.listens[i].getHost() == host && server.listens[i].getPort() == port)
			throw ConfigParseException(where(lineNum) + "Duplicate listen address '" + value + "'");
	}
	server.listens.push_back(ListenAddress(host, port));
}

void ConfigParser::applyServerDirective(ServerConfig &server, const std::string &name,
	const std::vector<std::string> &values, int lineNum)
{
	if (name == "listen")
	{
		requireCount(name, values, 1, lineNum);
		parseListen(server, values[0], lineNum);
	}
	else if (name == "server_name")
	{
		requireAtLeast(name, values, 1, lineNum);
		server.serverNames.insert(server.serverNames.end(), values.begin(), values.end());
	}
	else if (name == "error_page")
	{
		requireAtLeast(name, values, 2, lineNum);
		for (size_t i = 0; i + 1 < values.size(); i++)
		{
			int code = static_cast<int>(parseRangedNumber(values[i], 100, 599, "error code", lineNum));
			server.errorPages[code] = values.back();
		}
	}
	else if (name == "root")
	{
		requireCount(name, values, 1, lineNum);
		server.root = values[0];
	}
	else if (name == "index")
	{
		requireAtLeast(name, values, 1, lineNum);
		server.indexFiles.insert(server.indexFiles.end(), values.begin(), values.end());
	}
	else if (name == "client_max_body_size")
	{
		requireCount(name, values, 1, lineNum);
		server.maxBodySize = parseSize(values[0], lineNum);
	}
	else
		throw ConfigParseException(where(lineNum) + "Directive '" + name + "' is not valid in a server block");
}

void ConfigParser::applyLocationDirective(LocationConfig &location, const std::string &name,
	const std::vector<std::string> &values, int lineNum)
{
	if (name == "root")
	{
		requireCount(name, values, 1, lineNum);
		location.root = values[0];
	}
	else if (name == "client_max_body_size")
	{
		requireCount(name, values, 1, lineNum);
		location.maxBodySize = parseSize(values[0], lineNum);
	}
	else if (name == "index")
	{
		requireAtLeast(name, values, 1, lineNum);
		location.indexFiles.insert(location.indexFiles.end(), values.begin(), values.end());
	}
	else if (name == "allowed_methods")
	{
		requireAtLeast(name, values, 1, lineNum);
		for (size_t i = 0; i < values.size(); i++)
		{
			if (!isValidHttpMethod(values[i]))
				throw ConfigParseException(where(lineNum) + "Invalid HTTP method '" + values[i] + "'");
			location.allowedMethods.insert(values[i]);
		}
	}
	else if (name == "autoindex")
	{
		requireCount(name, values, 1, lineNum);
		if (values[0] == "on")
			location.autoindex = true;
		else if (values[0] == "off")
			location.autoindex = false;
		else
			throw ConfigParseException(where(lineNum) + "autoindex must be 'on' or 'off', got '" + values[0] + "'");
	}
	else if (name == "return")
	{
		requireCount(name, values, 2, lineNum);
		location.redirectCode = static_cast<int>(parseRangedNumber(values[0], 100, 599, "status code", lineNum));
		location.redirectTarget = values[1];
	}
	else if (name == "cgi_path")
	{
		requireCount(name, values, 1, lineNum);
		location.cgiInterpreters[cgiExtension(location.path, lineNum)] = values[0];
	}
	else if (name == "upload_store")
	{
		requireCount(name, values, 1, lineNum);
		location.uploadDirectory = values[0];
	}
	else
		throw ConfigParseException(where(lineNum) + "Directive '" + name + "' is not valid in a location block");
}

void ConfigParser::parse(const std::string &filepath)
{
	std::ifstream	file(filepath.c_str());
	if (!file.is_open())
		throw ConfigParseException("Cannot open config file: " + filepath);

	std::vector<ServerConfig> parsed;
	ServerConfig server;
	LocationConfig location("");
	int depth = 0;
	int lineNum = 0;
	std::string line;

	while (std::getline(file, line))
	{
		lineNum++;

		size_t comment_pos = line.find('#');
		if (comment_pos != std::string::npos)
			line = line.substr(0, comment_pos);

		std::vector<std::string> tokens = tokenize(trim(line));
		if (tokens.empty())
			continue;

		validateLine(tokens, lineNum);

		const std::string &first = tokens[0];

		if (tokens.size() == 1 && first == "}")
		{
			if (depth == 0)
				throw ConfigParseException(where(lineNum) + "Unexpected closing brace");
			if (depth == 2)
			{
				server.locations.push_back(location);
				depth = 1;
			}
			else
			{
				if (server.listens.empty())
					throw ConfigParseException(where(lineNum) + "No 'listen' directive found in server block");
				parsed.push_back(server);
				depth = 0;
			}
			continue;
		}

		if (tokens.back()[tokens.back().length() - 1] == '{')
		{
			if (first == "server")
			{
				if (depth != 0)
					throw ConfigParseException(where(lineNum) + "server block must be at top level");
				if (tokens.size() != 2)
					throw ConfigParseException(where(lineNum) + "Invalid server declaration");
				server = ServerConfig();
				depth = 1;
			}
			else if (first == "location")
			{
				if (depth != 1)
					throw ConfigParseException(where(lineNum) + "location block must be inside a server block");
				location = LocationConfig(locationPath(tokens, lineNum));
				depth = 2;
			}
			else
				throw ConfigParseException(where(lineNum) + "Unknown block '" + first + "'");
			continue;
		}

		if (depth == 0)
			throw ConfigParseException(where(lineNum) + "Directive '" + first + "' must be inside a server block");

		std::vector<std::string> values(tokens.begin() + 1, tokens.end());
		std::string &last_value = values.back();
		last_value = last_value.substr(0, last_value.length() - 1);
		if (last_value.empty())
			values.pop_back();

		if (depth == 1)
			applyServerDirective(server, first, values, lineNum);
		else
			applyLocationDirective(location, first, values, lineNum);
	}

	file.close();

	if (depth != 0)
		throw ConfigParseException("Mismatched braces in config file");

	servers = parsed;
}

const std::vector<ServerConfig> &ConfigParser::getServers() const
{
	return servers;
}

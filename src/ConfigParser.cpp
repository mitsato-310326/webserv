#include "../inc/ConfigParser.hpp"
#include <algorithm>
#include <sstream>
#include <cctype>

ConfigParser::ConfigParser() : hasListen(false)
{
}

ConfigParser::~ConfigParser()
{
}

std::string ConfigParser::trim(const std::string &str)
{
	size_t start = 0;
	while (start < str.length() && std::isspace(str[start]))
		start++;
	if (start == str.length())
		return "";
	size_t end = str.length() - 1;
	while (end >= start && std::isspace(str[end]))
		end--;
	return str.substr(start, end - start + 1);
}

std::vector<std::string> ConfigParser::tokenize(const std::string &line)
{
	std::vector<std::string> tokens;
	std::string trimmed = trim(line);
	if (trimmed.empty())
		return tokens;

	std::istringstream iss(trimmed);
	std::string token;
	while (iss >> token)
	{
		tokens.push_back(token);
	}
	return tokens;
}

bool isNumeric(const std::string &str)
{
	if (str.empty())
		return false;
	for (size_t i = 0; i < str.length(); i++)
	{
		if (!std::isdigit(str[i]))
			return false;
	}
	return true;
}

int stringToInt(const std::string &str)
{
	int result = 0;
	for (size_t i = 0; i < str.length(); i++)
	{
		result = result * 10 + (str[i] - '0');
	}
	return result;
}

bool isValidHttpMethod(const std::string &method)
{
	return method == "GET" || method == "POST" || method == "DELETE" || method == "PUT";
}

void ConfigParser::validateDirectiveValue(const std::string &directive, const std::string &value, int lineNum)
{
	std::string val = value;
	if (val[val.length() - 1] == ';')
		val = val.substr(0, val.length() - 1);

	if (directive == "listen")
	{
		if (!isNumeric(val))
			throw ConfigParseException("Line " + std::to_string(lineNum) + ": Invalid port number '" + value + "'");

		int port = stringToInt(val);
		if (port < 0 || port > 65535)
			throw ConfigParseException("Line " + std::to_string(lineNum) + ": Port number out of range (0-65535): " + value);

		hasListen = true;
	}
	else if (directive == "error_page")
	{
		if (!isNumeric(val))
			throw ConfigParseException("Line " + std::to_string(lineNum) + ": Invalid error code '" + value + "'");

		int code = stringToInt(val);
		if (code < 100 || code > 599)
			throw ConfigParseException("Line " + std::to_string(lineNum) + ": Error code out of range (100-599): " + value);
	}
	else if (directive == "autoindex")
	{
		if (val != "on" && val != "off")
			throw ConfigParseException("Line " + std::to_string(lineNum) + ": autoindex must be 'on' or 'off', got '" + value + "'");
	}
	else if (directive == "allowed_methods")
	{
		if (!isValidHttpMethod(val))
			throw ConfigParseException("Line " + std::to_string(lineNum) + ": Invalid HTTP method '" + value + "'");
	}
	else if (directive == "client_max_body_size")
	{
		// Allow numeric with optional unit suffix (K, M, G)
		if (val.empty())
			throw ConfigParseException("Line " + std::to_string(lineNum) + ": client_max_body_size must be numeric, got '" + value + "'");

		size_t i = 0;
		while (i < val.length() && std::isdigit(val[i]))
			i++;

		if (i == 0)
			throw ConfigParseException("Line " + std::to_string(lineNum) + ": client_max_body_size must be numeric, got '" + value + "'");

		if (i < val.length())
		{
			char unit = val[i];
			if (unit != 'K' && unit != 'M' && unit != 'G')
				throw ConfigParseException("Line " + std::to_string(lineNum) + ": Invalid unit in client_max_body_size: " + value);

			if (i + 1 != val.length())
				throw ConfigParseException("Line " + std::to_string(lineNum) + ": Invalid client_max_body_size format: " + value);
		}
	}
}

std::string toLower(const std::string &str)
{
	std::string result = str;
	for (size_t i = 0; i < result.length(); i++)
	{
		result[i] = std::tolower(result[i]);
	}
	return result;
}

void ConfigParser::validateLine(const std::vector<std::string> &tokens, const std::string &, int lineNum)
{
	if (tokens.empty())
		return;

	// Skip closing brace lines
	if (tokens.size() == 1 && tokens[0] == "}")
		return;

	std::string last_token = tokens[tokens.size() - 1];
	bool ends_with_brace = (last_token[last_token.length() - 1] == '{');
	bool ends_with_semicolon = (last_token[last_token.length() - 1] == ';');

	// Block opening should not end with semicolon
	if (ends_with_brace && ends_with_semicolon)
		throw ConfigParseException("Line " + std::to_string(lineNum) + ": Brace opening cannot have semicolon");

	// Check directive name is lowercase
	std::string directive = tokens[0];
	std::string lower_directive = toLower(directive);
	if (directive != lower_directive && directive != "}")
		throw ConfigParseException("Line " + std::to_string(lineNum) + ": Directive '" + directive + "' must be lowercase");

	// Block opening must have at least directive + { (e.g., "server {" or "location /path {")
	if (ends_with_brace && tokens.size() < 2)
		throw ConfigParseException("Line " + std::to_string(lineNum) + ": Block declaration incomplete");

	// location block must have a path
	if (directive == "location" && ends_with_brace && tokens.size() < 3)
		throw ConfigParseException("Line " + std::to_string(lineNum) + ": location block must have a path");

	// Directives must end with semicolon
	if (!ends_with_brace && !ends_with_semicolon)
		throw ConfigParseException("Line " + std::to_string(lineNum) + ": Missing semicolon at end of directive");

	// Directives must have a value (at least 2 tokens: directive + value)
	if (!ends_with_brace && tokens.size() < 2)
		throw ConfigParseException("Line " + std::to_string(lineNum) + ": Directive '" + tokens[0] + "' has no value");

	// Validate specific directive values
	if (!ends_with_brace && tokens.size() >= 2)
	{
		std::string value = tokens[1];
		validateDirectiveValue(directive, value, lineNum);
	}
}

void ConfigParser::parse(const std::string &filepath)
{
	std::ifstream	file(filepath.c_str());
	if (!file.is_open())
		throw ConfigParseException("Cannot open config file: " + filepath);

	std::string line;
	int brace_count = 0;
	int lineNum = 0;

	while (std::getline(file, line))
	{
		lineNum++;

		// Remove comments
		size_t comment_pos = line.find('#');
		if (comment_pos != std::string::npos)
			line = line.substr(0, comment_pos);

		line = trim(line);
		if (line.empty())
			continue;

		// Tokenize
		std::vector<std::string> tokens = tokenize(line);
		if (tokens.empty())
			continue;

		// Validate line syntax
		validateLine(tokens, line, lineNum);

		// Count braces
		for (size_t i = 0; i < line.length(); i++)
		{
			if (line[i] == '{')
				brace_count++;
			else if (line[i] == '}')
				brace_count--;
			if (brace_count < 0)
				throw ConfigParseException("Line " + std::to_string(lineNum) + ": Unexpected closing brace");
		}
	}

	file.close();

	if (brace_count != 0)
		throw ConfigParseException("Mismatched braces in config file");

	if (!hasListen)
		throw ConfigParseException("No 'listen' directive found in server block");
}

const std::map<std::string, std::string> &ConfigParser::getServerConfig() const
{
	return serverConfig;
}

const std::vector<std::map<std::string, std::string> > &ConfigParser::getLocations() const
{
	return locations;
}

void ConfigParser::validateDirective(const std::string &directive, const std::string &value)
{
	if (directive.empty() || value.empty())
		throw ConfigParseException("Empty directive or value");
}

void ConfigParser::parseBlock(std::istringstream &stream, std::string &line)
{
	(void)stream;
	(void)line;
}

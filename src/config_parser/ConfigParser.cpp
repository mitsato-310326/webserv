#include "config_parser/ConfigParser.hpp"
#include <cctype>
#include <fstream>
#include <limits>
#include <sstream>

/* ------------------------------------------------------------------------- */
/*  helpers                                                                  */
/* ------------------------------------------------------------------------- */

static std::string toText(long value)
{
	std::ostringstream out;
	out << value;
	return out.str();
}

static std::string where(int lineNum)
{
	return "Line " + toText(lineNum) + ": ";
}

static bool isLowercase(const std::string &str)
{
	for (size_t i = 0; i < str.length(); i++)
	{
		if (std::isupper(static_cast<unsigned char>(str[i])))
			return false;
	}
	return true;
}

static bool isSpecial(const std::string &token)
{
	return token == "{" || token == "}" || token == ";";
}

// 10進数の文字列を [min, max] の範囲で読む。桁あふれしないよう途中で打ち切る
static long parseRangedNumber(const std::string &text, long min, long max, const std::string &label, int lineNum)
{
	if (text.empty())
		throw ConfigParseException(where(lineNum) + "Invalid " + label + " '" + text + "'");
	long value = 0;
	for (size_t i = 0; i < text.length(); i++)
	{
		if (!std::isdigit(static_cast<unsigned char>(text[i])))
			throw ConfigParseException(where(lineNum) + "Invalid " + label + " '" + text + "'");
		if (value <= max)
			value = value * 10 + (text[i] - '0');
	}
	if (value < min || value > max)
		throw ConfigParseException(where(lineNum) + label + " out of range (" + toText(min) + "-"
			+ toText(max) + "): " + text);
	return value;
}

// "1024", "10K", "8m", "1G" などを byte 数に変換する
static size_t parseSize(const std::string &text, int lineNum)
{
	const std::string error = where(lineNum) + "Invalid client_max_body_size '" + text
		+ "' (expected a number with optional K/M/G unit)";
	const size_t sizeMax = std::numeric_limits<size_t>::max();

	size_t digits = 0;
	size_t value = 0;
	while (digits < text.length() && std::isdigit(static_cast<unsigned char>(text[digits])))
	{
		size_t d = static_cast<size_t>(text[digits] - '0');
		if (value > (sizeMax - d) / 10)
			throw ConfigParseException(error);
		value = value * 10 + d;
		digits++;
	}
	if (digits == 0 || text.length() - digits > 1)
		throw ConfigParseException(error);
	if (digits == text.length())
		return value;

	size_t multiplier;
	switch (std::toupper(static_cast<unsigned char>(text[digits])))
	{
		case 'K': multiplier = 1024UL; break;
		case 'M': multiplier = 1024UL * 1024; break;
		case 'G': multiplier = 1024UL * 1024 * 1024; break;
		default: throw ConfigParseException(error);
	}
	if (value > sizeMax / multiplier)
		throw ConfigParseException(error);
	return value * multiplier;
}

static bool isValidHttpMethod(const std::string &method)
{
	return method == "GET" || method == "POST" || method == "PUT" || method == "DELETE"
		|| method == "HEAD" || method == "OPTIONS" || method == "PATCH";
}

static bool isLocationModifier(const std::string &token)
{
	return token == "=" || token == "~" || token == "~*" || token == "^~";
}

// cgi_path は "location ~ \.ext$" の中でのみ有効。拡張子 ".ext" を取り出す
static std::string cgiExtension(const LocationConfig &location, int lineNum)
{
	const std::string &path = location.getPath();
	if (location.getModifier() != "~" || path.length() < 4 || path.compare(0, 2, "\\.") != 0
		|| path[path.length() - 1] != '$')
		throw ConfigParseException(where(lineNum) + "cgi_path needs a location like '~ \\.ext$', got '"
			+ (location.getModifier().empty() ? "" : location.getModifier() + " ") + path + "'");
	return "." + path.substr(2, path.length() - 3);
}

static void requireCount(const std::string &name, const std::vector<std::string> &values, size_t count, int lineNum)
{
	if (values.size() != count)
		throw ConfigParseException(where(lineNum) + "Directive '" + name + "' expects "
			+ toText(static_cast<long>(count)) + " value(s)");
}

static void requireAtLeast(const std::string &name, const std::vector<std::string> &values, size_t count, int lineNum)
{
	if (values.size() < count)
		throw ConfigParseException(where(lineNum) + "Directive '" + name + "' expects at least "
			+ toText(static_cast<long>(count)) + " value(s)");
}

// 1 つのブロック内で 1 回しか書けないディレクティブの重複を検出する
static void requireUnique(std::set<std::string> &seen, const std::string &name, int lineNum)
{
	if (!seen.insert(name).second)
		throw ConfigParseException(where(lineNum) + "Directive '" + name + "' is duplicate");
}

/* ------------------------------------------------------------------------- */
/*  ConfigParser                                                             */
/* ------------------------------------------------------------------------- */

ConfigParser::ConfigParser() : pos(0)
{
}

ConfigParser::~ConfigParser()
{
}

// ファイル全体をトークン列にする。行の区切りに依存しないので
// "server{", "root /a; }", "listen 80; root /x;" のような書き方も正しく扱える
void ConfigParser::tokenize(const std::string &content)
{
	tokens.clear();
	int line = 1;
	size_t i = 0;

	while (i < content.length())
	{
		char c = content[i];
		if (c == '\n')
		{
			line++;
			i++; 
		}
		else if (std::isspace(static_cast<unsigned char>(c)))
			i++;
		else if (c == '#')
		{
			while (i < content.length() && content[i] != '\n')
				i++;
		}
		else if (c == '{' || c == '}' || c == ';')
		{
			tokens.push_back(Token(std::string(1, c), line));
			i++;
		}
		else
		{
			size_t start = i;
			while (i < content.length() && !std::isspace(static_cast<unsigned char>(content[i]))
				&& content[i] != '{' && content[i] != '}' && content[i] != ';' && content[i] != '#')
				i++;
			tokens.push_back(Token(content.substr(start, i - start), line));
		}
	}
}

bool ConfigParser::atEnd() const
{
	return pos >= tokens.size();
}

const ConfigParser::Token &ConfigParser::current() const
{
	return tokens[pos];
}

int ConfigParser::lastLine() const
{
	return tokens.empty() ? 1 : tokens.back().line;
}

// "name value... ;" を 1 つ読む。呼び出し時 pos は name を指している
void ConfigParser::readDirective(std::string &name, std::vector<std::string> &values, int &lineNum)
{
	name = current().text;
	lineNum = current().line;
	pos++;

	if (!isLowercase(name))
		throw ConfigParseException(where(lineNum) + "Directive '" + name + "' must be lowercase");

	values.clear();
	while (!atEnd() && !isSpecial(current().text))
	{
		values.push_back(current().text);
		pos++;
	}
	if (atEnd() || current().text != ";")
		throw ConfigParseException(where(lineNum) + "Missing semicolon after directive '" + name + "'");
	pos++;

	if (values.empty())
		throw ConfigParseException(where(lineNum) + "Directive '" + name + "' has no value");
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

	// port 0 は「任意のポート」を意味し listen には使えないので 1 から
	unsigned short port = static_cast<unsigned short>(parseRangedNumber(portText, 1, 65535, "port number", lineNum));
	if (host.empty())
		host = "0.0.0.0";

	const std::vector<ListenAddress> &listens = server.getListens();
	for (size_t i = 0; i < listens.size(); i++)
	{
		if (listens[i].getHost() == host && listens[i].getPort() == port)
			throw ConfigParseException(where(lineNum) + "Duplicate listen address '" + value + "'");
	}
	server.addListen(ListenAddress(host, port));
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
		server.addServerNames(values);
	}
	else if (name == "error_page")
	{
		requireAtLeast(name, values, 2, lineNum);
		for (size_t i = 0; i + 1 < values.size(); i++)
		{
			int code = static_cast<int>(parseRangedNumber(values[i], 300, 599, "error code", lineNum));
			server.setErrorPage(code, values.back());
		}
	}
	else if (name == "root")
	{
		requireCount(name, values, 1, lineNum);
		server.setRoot(values[0]);
	}
	else if (name == "index")
	{
		requireAtLeast(name, values, 1, lineNum);
		server.addIndexFiles(values);
	}
	else if (name == "client_max_body_size")
	{
		requireCount(name, values, 1, lineNum);
		server.setMaxBodySize(parseSize(values[0], lineNum));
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
		location.setRoot(values[0]);
	}
	else if (name == "client_max_body_size")
	{
		requireCount(name, values, 1, lineNum);
		location.setMaxBodySize(parseSize(values[0], lineNum));
	}
	else if (name == "index")
	{
		requireAtLeast(name, values, 1, lineNum);
		location.addIndexFiles(values);
	}
	else if (name == "allowed_methods")
	{
		requireAtLeast(name, values, 1, lineNum);
		for (size_t i = 0; i < values.size(); i++)
		{
			if (!isValidHttpMethod(values[i]))
				throw ConfigParseException(where(lineNum) + "Invalid HTTP method '" + values[i] + "'");
			location.addAllowedMethod(values[i]);
		}
	}
	else if (name == "autoindex")
	{
		requireCount(name, values, 1, lineNum);
		if (values[0] == "on")
			location.setAutoindex(true);
		else if (values[0] == "off")
			location.setAutoindex(false);
		else
			throw ConfigParseException(where(lineNum) + "autoindex must be 'on' or 'off', got '" + values[0] + "'");
	}
	else if (name == "return")
	{
		requireCount(name, values, 2, lineNum);
		int code = static_cast<int>(parseRangedNumber(values[0], 100, 599, "status code", lineNum));
		location.setRedirect(code, values[1]);
	}
	else if (name == "cgi_path")
	{
		requireCount(name, values, 1, lineNum);
		location.setCgiInterpreter(cgiExtension(location, lineNum), values[0]);
	}
	else if (name == "upload_store")
	{
		requireCount(name, values, 1, lineNum);
		location.setUploadDirectory(values[0]);
	}
	else
		throw ConfigParseException(where(lineNum) + "Directive '" + name + "' is not valid in a location block");
}

// "location [modifier] path { ... }" を読む。呼び出し時 pos は "location" を指している
void ConfigParser::parseLocation(ServerConfig &server)
{
	int lineNum = current().line;
	pos++;

	std::vector<std::string> args;
	while (!atEnd() && !isSpecial(current().text))
	{
		args.push_back(current().text);
		pos++;
	}
	if (atEnd() || current().text != "{")
		throw ConfigParseException(where(lineNum) + "Expected '{' after location declaration");
	pos++;

	std::string modifier;
	std::string path;
	if (args.size() == 1 && !isLocationModifier(args[0]))
		path = args[0];
	else if (args.size() == 2 && isLocationModifier(args[0]))
	{
		modifier = args[0];
		path = args[1];
	}
	else if (args.empty() || (args.size() == 1 && isLocationModifier(args[0])))
		throw ConfigParseException(where(lineNum) + "location block must have a path");
	else
		throw ConfigParseException(where(lineNum) + "Invalid location declaration");

	const std::vector<LocationConfig> &existing = server.getLocations();
	for (size_t i = 0; i < existing.size(); i++)
	{
		if (existing[i].getModifier() == modifier && existing[i].getPath() == path)
			throw ConfigParseException(where(lineNum) + "Duplicate location '" + path + "'");
	}

	LocationConfig location(path, modifier);
	std::set<std::string> seen;
	while (true)
	{
		if (atEnd())
			throw ConfigParseException(where(lastLine()) + "Missing '}' for location block opened at line "
				+ toText(lineNum));
		const Token &token = current();
		if (token.text == "}")
		{
			pos++;
			break;
		}
		if (token.text == "{" || token.text == ";")
			throw ConfigParseException(where(token.line) + "Unexpected '" + token.text + "'");
		if (token.text == "location" || token.text == "server")
			throw ConfigParseException(where(token.line) + "'" + token.text + "' block is not allowed inside a location block");

		std::string name;
		std::vector<std::string> values;
		int directiveLine;
		readDirective(name, values, directiveLine);
		if (name != "index" && name != "allowed_methods")
			requireUnique(seen, name, directiveLine);
		applyLocationDirective(location, name, values, directiveLine);
	}
	server.addLocation(location);
}

// "server { ... }" を読む。呼び出し時 pos は "server" を指している
void ConfigParser::parseServer(std::vector<ServerConfig> &parsed)
{
	int lineNum = current().line;
	pos++;
	if (atEnd() || current().text != "{")
		throw ConfigParseException(where(lineNum) + "Invalid server declaration (expected 'server {')");
	pos++;

	ServerConfig server;
	std::set<std::string> seen;
	while (true)
	{
		if (atEnd())
			throw ConfigParseException(where(lastLine()) + "Missing '}' for server block opened at line "
				+ toText(lineNum));
		const Token &token = current();
		if (token.text == "}")
		{
			pos++;
			break;
		}
		if (token.text == "{" || token.text == ";")
			throw ConfigParseException(where(token.line) + "Unexpected '" + token.text + "'");
		if (token.text == "location")
		{
			parseLocation(server);
			continue;
		}
		if (token.text == "server")
			throw ConfigParseException(where(token.line) + "server block must be at top level");

		std::string name;
		std::vector<std::string> values;
		int directiveLine;
		readDirective(name, values, directiveLine);
		if (name == "root" || name == "client_max_body_size")
			requireUnique(seen, name, directiveLine);
		applyServerDirective(server, name, values, directiveLine);
	}

	if (server.getListens().empty())
		throw ConfigParseException(where(lineNum) + "No 'listen' directive found in server block");
	parsed.push_back(server);
}

void ConfigParser::parse(const std::string &filepath)
{
	std::ifstream file(filepath.c_str());
	if (!file.is_open())
		throw ConfigParseException("Cannot open config file: " + filepath);

	std::ostringstream buffer;
	buffer << file.rdbuf();
	if (file.bad())
		throw ConfigParseException("Failed to read config file: " + filepath);

	tokenize(buffer.str());
	pos = 0;

	std::vector<ServerConfig> parsed;
	while (!atEnd())
	{
		const Token &token = current();
		if (token.text == "server")
			parseServer(parsed);
		else if (token.text == "}")
			throw ConfigParseException(where(token.line) + "Unexpected closing brace");
		else
			throw ConfigParseException(where(token.line) + "'" + token.text + "' must be inside a server block");
	}

	if (parsed.empty())
		throw ConfigParseException("No server block found in config file: " + filepath);

	// root の validation と location への inherit
	for (size_t i = 0; i < parsed.size(); i++)
	{
		ServerConfig &server = parsed[i];
		const std::vector<LocationConfig> &locations = server.getLocations();

		// location の root が空なら server の root を設定
		for (size_t j = 0; j < locations.size(); j++)
		{
			LocationConfig &loc = const_cast<LocationConfig &>(locations[j]);
			if (loc.getRoot().empty())
			{
				loc.setRoot(server.getRoot());
			}
		}

		// location が return（redirect）を持たず、root が空なら error
		bool needsValidation = false;
		for (size_t j = 0; j < locations.size(); j++)
		{
			// return コードが 0 ならリダイレクトなし＝ファイルを serve する
			if (locations[j].getRedirectCode() == 0 && locations[j].getRoot().empty())
				needsValidation = true;
		}

		if (needsValidation)
			throw ConfigParseException("No root directory specified for a file-serving location");
	}

	// 途中で例外が出た場合に以前の結果を壊さないよう、最後にまとめて差し替える
	servers = parsed;
}

const std::vector<ServerConfig> &ConfigParser::getServers() const
{
	return servers;
}

#include "StaticFile.hpp"
#include "ResponseHelpers.hpp"
#include "config_parser/ServerConfig.hpp"
#include <algorithm>
#include <cctype>
#include <dirent.h>
#include <fstream>
#include <iterator>
#include <sys/stat.h>
#include <unistd.h>

bool NormalizePath(const std::string& path, std::string& normalized)
{
	std::vector<std::string> segments;
	std::string::size_type start = 0;
	while (start <= path.size())
	{
		std::string::size_type slash = path.find('/', start);
		if (slash == std::string::npos)
			slash = path.size();
		const std::string segment = path.substr(start, slash - start);
		if (segment == "..")
		{
			if (segments.empty())
				return (false);
			segments.pop_back();
		}
		else if (!segment.empty() && segment != ".")
			segments.push_back(segment);
		start = slash + 1;
	}
	normalized = "/";
	for (std::size_t i = 0; i < segments.size(); ++i)
		normalized += segments[i] + (i + 1 < segments.size() ? "/" : "");
	// フォルダを指す "/docs/" の末尾の / は残す（301 の判断に使う）
	const bool trailingSlash = !path.empty() && path[path.size() - 1] == '/';
	const bool endsWithDots = path.size() >= 2 && (path.compare(path.size() - 2, 2, "/.") == 0
		|| (path.size() >= 3 && path.compare(path.size() - 3, 3, "/..") == 0));
	if (!segments.empty() && (trailingSlash || endsWithDots))
		normalized += "/";
	return (true);
}

// root の末尾の / と、パスの先頭の / が重ならないようにつなぐ。
static std::string JoinPath(const std::string& root, const std::string& urlPath)
{
	if (!root.empty() && root[root.size() - 1] == '/')
		return (root.substr(0, root.size() - 1) + urlPath);
	return (root + urlPath);
}

static bool IsReadableFile(const std::string& path)
{
	struct stat info;
	return (stat(path.c_str(), &info) == 0 && S_ISREG(info.st_mode) && access(path.c_str(), R_OK) == 0);
}

static std::string EscapeHtml(const std::string& text)
{
	std::string escaped;
	for (std::size_t i = 0; i < text.size(); ++i)
	{
		switch (text[i])
		{
			case '&': escaped += "&amp;"; break;
			case '<': escaped += "&lt;"; break;
			case '>': escaped += "&gt;"; break;
			case '"': escaped += "&quot;"; break;
			case '\'': escaped += "&#39;"; break;
			default: escaped += text[i];
		}
	}
	return (escaped);
}

// リンクの href に使えない文字（空白や # など）を %XX にする。
static std::string EncodeUrl(const std::string& text)
{
	static const char hex[] = "0123456789ABCDEF";
	std::string encoded;
	for (std::size_t i = 0; i < text.size(); ++i)
	{
		const unsigned char c = static_cast<unsigned char>(text[i]);
		if (std::isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~' || c == '/')
			encoded += static_cast<char>(c);
		else
		{
			encoded += '%';
			encoded += hex[c >> 4];
			encoded += hex[c & 0x0F];
		}
	}
	return (encoded);
}

static HttpResponse ServeFile(const std::string& fullPath, const ServerConfig& server)
{
	// 通常のファイルは poll を通さずに読んでよい（課題で明記されている）。
	std::ifstream file(fullPath.c_str(), std::ios::in | std::ios::binary);
	if (!file.is_open())
		return (MakeErrorResponse(403, &server));
	const std::string body((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
	if (file.bad())
		return (MakeErrorResponse(500, &server));
	HttpResponse response(200);
	response.SetBody(body, MimeType(fullPath));
	return (response);
}

static HttpResponse DirectoryListing(const std::string& urlPath, const std::string& fullPath,
	const ServerConfig& server)
{
	DIR* directory = opendir(fullPath.c_str());
	if (directory == NULL)
		return (MakeErrorResponse(403, &server));
	std::vector<std::string> names;
	for (dirent* entry = readdir(directory); entry != NULL; entry = readdir(directory))
	{
		const std::string name = entry->d_name;
		if (name == "." || name == "..")
			continue;
		struct stat info;
		const bool isDirectory = stat((fullPath + name).c_str(), &info) == 0 && S_ISDIR(info.st_mode);
		names.push_back(isDirectory ? name + "/" : name);
	}
	closedir(directory);
	std::sort(names.begin(), names.end());

	const std::string title = "Index of " + EscapeHtml(urlPath);
	std::string body = "<!DOCTYPE html>\n<html>\n<head><title>" + title + "</title></head>\n<body>\n<h1>"
		+ title + "</h1>\n<hr>\n<ul>\n";
	if (urlPath != "/")
		body += "<li><a href=\"../\">../</a></li>\n";
	for (std::size_t i = 0; i < names.size(); ++i)
		body += "<li><a href=\"" + EncodeUrl(names[i]) + "\">" + EscapeHtml(names[i]) + "</a></li>\n";
	body += "</ul>\n<hr>\n</body>\n</html>\n";
	HttpResponse response(200);
	response.SetBody(body, "text/html");
	return (response);
}

static HttpResponse ServeDirectory(const StaticTarget& target, const std::string& fullPath,
	const ServerConfig& server)
{
	// "/docs" のように末尾の / がなければ、"/docs/" へ案内する（相対リンクを正しく効かせるため）。
	if (target.urlPath[target.urlPath.size() - 1] != '/')
	{
		HttpResponse response(301);
		response.SetHeader("Location", EncodeUrl(target.urlPath) + "/");
		return (response);
	}
	for (std::size_t i = 0; i < target.indexFiles.size(); ++i)
	{
		const std::string candidate = fullPath + target.indexFiles[i];
		if (IsReadableFile(candidate))
			return (ServeFile(candidate, server));
	}
	if (target.autoindex)
		return (DirectoryListing(target.urlPath, fullPath, server));
	return (MakeErrorResponse(403, &server));
}

HttpResponse ServeGet(const StaticTarget& target, const ServerConfig& server)
{
	const std::string fullPath = JoinPath(target.root, target.urlPath);
	struct stat info;
	if (stat(fullPath.c_str(), &info) != 0)
		return (MakeErrorResponse(404, &server));
	if (S_ISDIR(info.st_mode))
		return (ServeDirectory(target, fullPath, server));
	if (!S_ISREG(info.st_mode) || access(fullPath.c_str(), R_OK) != 0)
		return (MakeErrorResponse(403, &server));
	return (ServeFile(fullPath, server));
}

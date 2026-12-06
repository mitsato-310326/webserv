#include "StaticFile.hpp"
#include "PathUtils.hpp"
#include "HttpError.hpp"
#include "ResponseHelpers.hpp"
#include <algorithm>
#include <cctype>
#include <dirent.h>
#include <fstream>
#include <iomanip>
#include <iterator>
#include <sstream>
#include <sys/stat.h>
#include <unistd.h>

// root の末尾の / と、パスの先頭の / が重ならないようにつなぐ。
static std::string JoinPath(const std::string& root, const std::string& urlPath)
{
	if (EndsWith(root, "/"))
		return (root.substr(0, root.size() - 1) + urlPath);
	return (root + urlPath);
}

static bool IsUrlSafe(unsigned char c)
{
	return (std::isalnum(c) || std::string("-_.~/").find(static_cast<char>(c)) != std::string::npos);
}

// リンクの href に使えない文字（空白や # など）を %XX にする。
static std::string EncodeUrl(const std::string& text)
{
	std::ostringstream encoded;
	encoded << std::hex << std::uppercase << std::setfill('0');
	for (std::string::const_iterator it = text.begin(); it != text.end(); ++it)
	{
		const unsigned char c = static_cast<unsigned char>(*it);
		if (IsUrlSafe(c))
			encoded << *it;
		else
			encoded << '%' << std::setw(2) << static_cast<int>(c);
	}
	return (encoded.str());
}

static HttpResponse ServeFile(const std::string& fullPath)
{
	if (access(fullPath.c_str(), R_OK) != 0)
		throw HttpError(403);
	// 通常のファイルは poll を通さずに読んでよい（課題で明記されている）。
	std::ifstream file(fullPath.c_str(), std::ios::in | std::ios::binary);
	if (!file.is_open())
		throw HttpError(403);
	const std::string body((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
	if (file.bad())
		throw HttpError(500);
	HttpResponse response(200);
	response.SetBody(body, MimeType(fullPath));
	return (response);
}

static HttpResponse DirectoryListing(const std::string& urlPath, const std::string& fullPath)
{
	DIR* directory = opendir(fullPath.c_str());
	if (directory == NULL)
		throw HttpError(403);
	std::vector<std::string> names;
	for (dirent* entry = readdir(directory); entry != NULL; entry = readdir(directory))
	{
		const std::string name = entry->d_name;
		switch (ClassifySegment(name))
		{
			case SegmentSkip:
			case SegmentParent:
				break;
			case SegmentName:
				names.push_back(ClassifyPath(fullPath + name) == PathDirectory ? name + "/" : name);
				break;
		}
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

static HttpResponse ServeDirectory(const StaticTarget& target, const std::string& fullPath)
{
	// "/docs" のように末尾の / がなければ、"/docs/" へ案内する（相対リンクを正しく効かせるため）。
	if (!EndsWith(target.urlPath, "/"))
	{
		HttpResponse response(301);
		response.SetHeader("Location", EncodeUrl(target.urlPath) + "/");
		return (response);
	}
	for (std::size_t i = 0; i < target.indexFiles.size(); ++i)
	{
		const std::string candidate = fullPath + target.indexFiles[i];
		switch (ClassifyPath(candidate))
		{
			case PathFile:
				return (ServeFile(candidate));
			case PathMissing:
			case PathDirectory:
			case PathOther:
				break;
		}
	}
	if (!target.autoindex)
		throw HttpError(403);
	return (DirectoryListing(target.urlPath, fullPath));
}

HttpResponse ServeGet(const StaticTarget& target)
{
	const std::string fullPath = JoinPath(target.root, target.urlPath);
	switch (ClassifyPath(fullPath))
	{
		case PathMissing:
			throw HttpError(404);
		case PathDirectory:
			return (ServeDirectory(target, fullPath));
		case PathFile:
			return (ServeFile(fullPath));
		case PathOther:
			break;
	}
	throw HttpError(403);
}

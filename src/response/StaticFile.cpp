#include "StaticFile.hpp"
#include "HttpError.hpp"
#include "ResponseHelpers.hpp"
#include <algorithm>
#include <cctype>
#include <dirent.h>
#include <fstream>
#include <iterator>
#include <sys/stat.h>
#include <unistd.h>

enum SegmentKind
{
	SegmentSkip,    // 空（"//"）や "."
	SegmentParent,  // ".."
	SegmentName
};

static SegmentKind ClassifySegment(const std::string& segment)
{
	if (segment.empty() || segment == ".")
		return (SegmentSkip);
	if (segment == "..")
		return (SegmentParent);
	return (SegmentName);
}

static bool EndsWith(const std::string& text, const std::string& suffix)
{
	return (text.size() >= suffix.size() && text.compare(text.size() - suffix.size(), suffix.size(), suffix) == 0);
}

std::string NormalizePath(const std::string& path)
{
	std::vector<std::string> segments;
	std::string::size_type start = 0;
	while (start <= path.size())
	{
		std::string::size_type slash = path.find('/', start);
		if (slash == std::string::npos)
			slash = path.size();
		const std::string segment = path.substr(start, slash - start);
		switch (ClassifySegment(segment))
		{
			case SegmentSkip:
				break;
			case SegmentParent:
				if (segments.empty())
					throw HttpError(403);
				segments.pop_back();
				break;
			case SegmentName:
				segments.push_back(segment);
				break;
		}
		start = slash + 1;
	}
	std::string normalized = "/";
	for (std::size_t i = 0; i < segments.size(); ++i)
		normalized += segments[i] + (i + 1 < segments.size() ? "/" : "");
	// フォルダを指す "/docs/" の末尾の / は残す（301 の判断に使う）
	if (!segments.empty() && (EndsWith(path, "/") || EndsWith(path, "/.") || EndsWith(path, "/..")))
		normalized += "/";
	return (normalized);
}

PathKind ClassifyPath(const std::string& path)
{
	struct stat info;
	if (stat(path.c_str(), &info) != 0)
		return (PathMissing);
	if (S_ISDIR(info.st_mode))
		return (PathDirectory);
	if (S_ISREG(info.st_mode))
		return (PathFile);
	return (PathOther);
}

// root の末尾の / と、パスの先頭の / が重ならないようにつなぐ。
static std::string JoinPath(const std::string& root, const std::string& urlPath)
{
	if (EndsWith(root, "/"))
		return (root.substr(0, root.size() - 1) + urlPath);
	return (root + urlPath);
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
		switch (c)
		{
			case '-': case '_': case '.': case '~': case '/':
				encoded += static_cast<char>(c);
				break;
			default:
				if (std::isalnum(c))
					encoded += static_cast<char>(c);
				else
				{
					encoded += '%';
					encoded += hex[c >> 4];
					encoded += hex[c & 0x0F];
				}
		}
	}
	return (encoded);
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

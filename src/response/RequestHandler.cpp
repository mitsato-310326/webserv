#include "RequestHandler.hpp"
#include "HttpError.hpp"
#include "Methods.hpp"
#include "ResponseHelpers.hpp"
#include "PathUtils.hpp"
#include "StringUtils.hpp"
#include "config_parser/ServerConfig.hpp"
#include <map>
#include <set>
#include <unistd.h>

static const unsigned int SUPPORTED_MAJOR_VERSION = 1;

static HandlerResult Respond(const HttpResponse& response)
{
	HandlerResult result;
	result.response = response;
	return (result);
}

// `location ~ \.py$` のような拡張子用の location は path が '/' で始まらない。
static bool IsPrefixLocation(const LocationConfig& location)
{
	return (!location.getPath().empty() && location.getPath()[0] == '/');
}

// path に先頭一致する location のうち、一番長いものを選ぶ。
// "/upload" は "/upload" と "/upload/..." に一致し、"/uploadfiles" には一致しない。
static const LocationConfig* MatchLocation(const ServerConfig& server, const std::string& path)
{
	const std::vector<LocationConfig>& locations = server.getLocations();
	const LocationConfig* best = NULL;
	std::size_t bestLength = 0;
	for (std::size_t i = 0; i < locations.size(); ++i)
	{
		if (!IsPrefixLocation(locations[i]))
			continue;
		const std::string& prefix = locations[i].getPath();
		if (path.compare(0, prefix.size(), prefix) != 0)
			continue;
		const bool boundary = path.size() == prefix.size() || prefix[prefix.size() - 1] == '/'
			|| path[prefix.size()] == '/';
		if (boundary && (best == NULL || prefix.size() > bestLength))
		{
			best = &locations[i];
			bestLength = prefix.size();
		}
	}
	return (best);
}

struct CgiMatch
{
	const LocationConfig* cgiLocation;
	const LocationConfig* scriptLocation;
	std::string scriptUrl;
	std::string pathInfo;
	std::string extension;

	CgiMatch() : cgiLocation(NULL), scriptLocation(NULL) {}
};

static bool IsExistingDirectory(const ServerConfig& server, const LocationConfig& cgiLocation,
	const LocationConfig* scriptLocation, const std::string& scriptUrl)
{
	const LocationConfig* rootSource = cgiLocation.getRoot().empty() ? scriptLocation : &cgiLocation;
	const std::string& root = (rootSource && !rootSource->getRoot().empty())
		? rootSource->getRoot() : server.getRoot();
	if (root.empty())
		return (false);
	return (ClassifyPath(JoinPath(root, scriptUrl)) == PathDirectory);
}

// 設定順を保ちつつ、URL の先頭に最も近い拡張子付きの区切りを探す。
// 拡張子だけのセグメント（"/.py"）や、後ろにパスが続く実在ディレクトリ（"/v1.py/index.html"）は除外する。
static bool FindCgiMatch(const ServerConfig& server, const std::string& path, CgiMatch& match)
{
	// 末尾にも / を足すと、"/shop.py" と "/shop.py/extra" を同じ条件で探せる。
	const std::string pathWithSlash = path + '/';
	std::size_t bestEnd = std::string::npos;
	const std::vector<LocationConfig>& locations = server.getLocations();
	for (std::size_t i = 0; i < locations.size(); ++i)
	{
		const std::map<std::string, std::string>& interpreters = locations[i].getCgiInterpreters();
		for (std::map<std::string, std::string>::const_iterator it = interpreters.begin();
			it != interpreters.end(); ++it)
		{
			std::size_t searchFrom = 0;
			std::size_t pos;
			while (FindSubstring(pathWithSlash, it->first + "/", pos, searchFrom))
			{
				const std::size_t end = pos + it->first.size();
				searchFrom = end;
				if (pos == 0 || pathWithSlash[pos - 1] == '/')
					continue;
				if (end >= bestEnd)
					break;
				const std::pair<std::string, std::string> scriptAndInfo = SplitAt(path, end);
				const LocationConfig* scriptLocation = MatchLocation(server, scriptAndInfo.first);
				if (end < path.size() && IsExistingDirectory(server, locations[i], scriptLocation, scriptAndInfo.first))
					continue;
				bestEnd = end;
				match.cgiLocation = &locations[i];
				match.scriptLocation = scriptLocation;
				match.scriptUrl = scriptAndInfo.first;
				match.pathInfo = scriptAndInfo.second;
				match.extension = it->first;
				break;
			}
		}
	}
	return (match.cgiLocation != NULL);
}

static std::size_t MaxBodySizeFor(const ServerConfig& server, const LocationConfig* location)
{
	if (location && location->getMaxBodySize() > 0)
		return (location->getMaxBodySize());
	return (server.getMaxBodySize());
}

// allowed_methods が書かれていなければ、実装済みの GET・POST・DELETE を許可する。
static std::set<std::string> AllowedMethodsFor(const LocationConfig* location)
{
	if (location && !location->getAllowedMethods().empty())
		return (location->getAllowedMethods());
	std::set<std::string> methods;
	methods.insert("GET");
	methods.insert("POST");
	methods.insert("DELETE");
	return (methods);
}

static std::string JoinMethods(const std::set<std::string>& methods)
{
	std::string joined;
	for (std::set<std::string>::const_iterator it = methods.begin(); it != methods.end(); ++it)
		joined += (joined.empty() ? "" : ", ") + *it;
	return (joined);
}

enum Method
{
	MethodGet,
	MethodPost,
	MethodDelete,
	MethodOther  // 文法は正しいが実装していないメソッド（PUT など）
};

static Method ParseMethod(const std::string& method)
{
	if (method == "GET")
		return (MethodGet);
	if (method == "POST")
		return (MethodPost);
	if (method == "DELETE")
		return (MethodDelete);
	return (MethodOther);
}

static HandlerResult Redirect(const LocationConfig& location)
{
	HttpResponse response(location.getRedirectCode());
	response.SetHeader("Location", location.getRedirectTarget());
	return (Respond(response));
}

static void CheckMethodAllowed(const std::string& method, const LocationConfig* location)
{
	const std::set<std::string> allowed = AllowedMethodsFor(location);
	if (!allowed.count(method))
		throw HttpError(405, "Allow", JoinMethods(allowed));
}

static void CheckBodySize(const HttpRequests& request, const ServerConfig& server, const LocationConfig* location)
{
	if (request.body.size() > MaxBodySizeFor(server, location))
		throw HttpError(413);
}

static HandlerResult RunCgi(const std::string& path, const ServerConfig& server,
	const LocationConfig& cgiLocation, const LocationConfig* prefixLocation,
	const std::string& pathInfo, const std::string& extension)
{
	const LocationConfig* rootSource = cgiLocation.getRoot().empty() ? prefixLocation : &cgiLocation;
	const std::string scriptPath = JoinPath(RootFor(server, rootSource), path);
	switch (ClassifyPath(scriptPath))
	{
		case PathMissing:
			throw HttpError(404);
		case PathDirectory:
		case PathOther:
			throw HttpError(403);
		case PathFile:
			break;
	}
	if (access(scriptPath.c_str(), R_OK) != 0)
		throw HttpError(403);
	HandlerResult result;
	result.kind = HandlerResult::RunCgi;
	result.scriptPath = scriptPath;
	result.scriptName = path;
	result.pathInfo = pathInfo;
	result.interpreter = cgiLocation.getCgiInterpreters().find(extension)->second;
	return (result);
}

// 次にすることを決める。エラーと決まった時点で HttpError を投げる。
static HandlerResult Decide(const HttpRequests& request, const ServerConfig& server)
{
	if (request.versionMajor != SUPPORTED_MAJOR_VERSION)
		throw HttpError(505);

	// "." と ".." を整理したパスを、以後の判断すべてに使う。
	const std::string path = NormalizePath(request.path);
	CgiMatch cgi;
	if (FindCgiMatch(server, path, cgi))
	{
		const LocationConfig* location = cgi.scriptLocation;
		if (location && location->getRedirectCode() != 0)
			return (Redirect(*location));
		CheckMethodAllowed(request.method, location);
		CheckBodySize(request, server, location);
		return (RunCgi(cgi.scriptUrl, server, *cgi.cgiLocation,
			location, cgi.pathInfo, cgi.extension));
	}

	const LocationConfig* location = MatchLocation(server, path);
	if (location && location->getRedirectCode() != 0)
		return (Redirect(*location));
	CheckMethodAllowed(request.method, location);
	CheckBodySize(request, server, location);

	// ここから先はメソッドごとの処理（src/methods/）。
	const RequestContext context = {request, path, server, location};
	switch (ParseMethod(request.method))
	{
		case MethodGet:
			return (Respond(HandleGet(context)));
		case MethodPost:
			return (Respond(HandlePost(context)));
		case MethodDelete:
			return (Respond(HandleDelete(context)));
		case MethodOther:
			break;
	}
	throw HttpError(501);
}

HandlerResult RequestHandler::Handle(const HttpRequests& request, const ServerConfig& server)
{
	try
	{
		return (Decide(request, server));
	}
	catch (const HttpError& error)
	{
		HttpResponse response = MakeErrorResponse(error.Status(), &server);
		for (std::size_t i = 0; i < error.Headers().size(); ++i)
			response.SetHeader(error.Headers()[i].name, error.Headers()[i].value);
		return (Respond(response));
	}
}

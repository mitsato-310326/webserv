#include "RequestHandler.hpp"
#include "ResponseHelpers.hpp"
#include "StaticFile.hpp"
#include "config_parser/ServerConfig.hpp"
#include <set>
#include <sys/stat.h>

static const unsigned int SUPPORTED_MAJOR_VERSION = 1;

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
			default: escaped += text[i];
		}
	}
	return (escaped);
}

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

// 最後の '/' より後ろにある拡張子（".py" など）。なければ空。
static std::string Extension(const std::string& path)
{
	const std::string::size_type dot = path.rfind('.');
	const std::string::size_type slash = path.rfind('/');
	if (dot == std::string::npos || (slash != std::string::npos && dot < slash))
		return ("");
	return (path.substr(dot));
}

// 拡張子に対応する cgi_path を持つ location を探す。
static const LocationConfig* MatchCgiLocation(const ServerConfig& server, const std::string& path)
{
	const std::string extension = Extension(path);
	if (extension.empty())
		return (NULL);
	const std::vector<LocationConfig>& locations = server.getLocations();
	for (std::size_t i = 0; i < locations.size(); ++i)
	{
		if (locations[i].getCgiInterpreters().count(extension))
			return (&locations[i]);
	}
	return (NULL);
}

static const std::string& RootFor(const ServerConfig& server, const LocationConfig* location)
{
	if (location && !location->getRoot().empty())
		return (location->getRoot());
	return (server.getRoot());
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

static bool IsImplementedMethod(const std::string& method)
{
	return (method == "GET" || method == "POST" || method == "DELETE");
}

static HandlerResult Redirect(const LocationConfig& location)
{
	HttpResponse response(location.getRedirectCode());
	response.SetHeader("Location", location.getRedirectTarget());
	return (Respond(response));
}

static HandlerResult RunCgi(const std::string& path, const ServerConfig& server,
	const LocationConfig& cgiLocation, const LocationConfig* prefixLocation)
{
	const LocationConfig* rootSource = cgiLocation.getRoot().empty() ? prefixLocation : &cgiLocation;
	const std::string scriptPath = RootFor(server, rootSource) + path;
	struct stat info;
	if (stat(scriptPath.c_str(), &info) != 0)
		return (Respond(MakeErrorResponse(404, &server)));
	if (!S_ISREG(info.st_mode))
		return (Respond(MakeErrorResponse(403, &server)));

	HandlerResult result;
	result.kind = HandlerResult::RunCgi;
	result.scriptPath = scriptPath;
	result.interpreter = cgiLocation.getCgiInterpreters().find(Extension(path))->second;
	return (result);
}

// index は location → server の順に、どちらにもなければ index.html を探す。
static std::vector<std::string> IndexFilesFor(const ServerConfig& server, const LocationConfig* location)
{
	if (location && !location->getIndexFiles().empty())
		return (location->getIndexFiles());
	if (!server.getIndexFiles().empty())
		return (server.getIndexFiles());
	return (std::vector<std::string>(1, "index.html"));
}

static HandlerResult Get(const std::string& path, const ServerConfig& server, const LocationConfig* location)
{
	StaticTarget target;
	target.urlPath = path;
	target.root = RootFor(server, location);
	target.indexFiles = IndexFilesFor(server, location);
	target.autoindex = location && location->getAutoindex();
	return (Respond(ServeGet(target, server)));
}

// POST・DELETE を実装するまでの仮の返事。
static HandlerResult Placeholder(const HttpRequests& request, const ServerConfig& server,
	const LocationConfig* location)
{
	HttpResponse response(200);
	response.SetBody("<!DOCTYPE html>\n<html>\n<body>\n<h1>webserv</h1>\n<p>"
		+ EscapeHtml(request.method) + " " + EscapeHtml(request.path) + "</p>\n<p>location: "
		+ EscapeHtml(location ? location->getPath() : "(none)") + "</p>\n<p>root: "
		+ EscapeHtml(RootFor(server, location)) + "</p>\n</body>\n</html>\n", "text/html");
	return (Respond(response));
}

HandlerResult RequestHandler::Handle(const HttpRequests& request, const ServerConfig& server)
{
	if (request.versionMajor != SUPPORTED_MAJOR_VERSION)
		return (Respond(MakeErrorResponse(505, &server)));

	// "." と ".." を整理したパスを、以後の判断すべてに使う。root の外に出るなら断る。
	std::string path;
	if (!NormalizePath(request.path, path))
		return (Respond(MakeErrorResponse(403, &server)));

	const LocationConfig* location = MatchLocation(server, path);
	if (location && location->getRedirectCode() != 0)
		return (Redirect(*location));

	const std::set<std::string> allowed = AllowedMethodsFor(location);
	if (!allowed.count(request.method))
	{
		HttpResponse response = MakeErrorResponse(405, &server);
		response.SetHeader("Allow", JoinMethods(allowed));
		return (Respond(response));
	}
	if (!IsImplementedMethod(request.method))
		return (Respond(MakeErrorResponse(501, &server)));
	if (request.body.size() > MaxBodySizeFor(server, location))
		return (Respond(MakeErrorResponse(413, &server)));

	const LocationConfig* cgiLocation = MatchCgiLocation(server, path);
	if (cgiLocation)
		return (RunCgi(path, server, *cgiLocation, location));
	if (request.method == "GET")
		return (Get(path, server, location));
	return (Placeholder(request, server, location));
}

#include "RequestHandler.hpp"
#include "HttpError.hpp"
#include "Methods.hpp"
#include "ResponseHelpers.hpp"
#include "StaticFile.hpp"
#include "config_parser/ServerConfig.hpp"
#include <algorithm>
#include <set>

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

// 最後の '/' より後ろにある拡張子（".py" など）。なければ空。
static std::string Extension(const std::string& path)
{
	const std::string::size_type dot = path.rfind('.');
	const std::string::size_type slash = path.rfind('/');
	if (dot == std::string::npos || (slash != std::string::npos && dot < slash))
		return ("");
	return (path.substr(dot));
}

// std::find_if で、拡張子に対応する cgi_path を持つ location を探すための関数オブジェクト。
struct HasCgiFor
{
	explicit HasCgiFor(const std::string& extension) : extension(extension) {}
	bool operator()(const LocationConfig& location) const { return (location.getCgiInterpreters().count(extension) > 0); }
	std::string extension;
};

static const LocationConfig* MatchCgiLocation(const ServerConfig& server, const std::string& path)
{
	const std::string extension = Extension(path);
	if (extension.empty())
		return (NULL);
	const std::vector<LocationConfig>& locations = server.getLocations();
	const std::vector<LocationConfig>::const_iterator found
		= std::find_if(locations.begin(), locations.end(), HasCgiFor(extension));
	return (found == locations.end() ? NULL : &*found);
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
	const LocationConfig& cgiLocation, const LocationConfig* prefixLocation)
{
	const LocationConfig* rootSource = cgiLocation.getRoot().empty() ? prefixLocation : &cgiLocation;
	const std::string scriptPath = RootFor(server, rootSource) + path;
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
	HandlerResult result;
	result.kind = HandlerResult::RunCgi;
	result.scriptPath = scriptPath;
	result.interpreter = cgiLocation.getCgiInterpreters().find(Extension(path))->second;
	return (result);
}

// 次にすることを決める。エラーと決まった時点で HttpError を投げる。
static HandlerResult Decide(const HttpRequests& request, const ServerConfig& server)
{
	if (request.versionMajor != SUPPORTED_MAJOR_VERSION)
		throw HttpError(505);

	// "." と ".." を整理したパスを、以後の判断すべてに使う。
	const std::string path = NormalizePath(request.path);
	const LocationConfig* location = MatchLocation(server, path);
	if (location && location->getRedirectCode() != 0)
		return (Redirect(*location));
	CheckMethodAllowed(request.method, location);
	CheckBodySize(request, server, location);

	const LocationConfig* cgiLocation = MatchCgiLocation(server, path);
	if (cgiLocation)
		return (RunCgi(path, server, *cgiLocation, location));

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

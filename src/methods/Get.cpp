#include "Methods.hpp"
#include "ResponseHelpers.hpp"
#include "StaticFile.hpp"
#include "config_parser/ServerConfig.hpp"

// index は location → server の順に、どちらにもなければ index.html を探す。
static std::vector<std::string> IndexFilesFor(const RequestContext& context)
{
	if (context.location && !context.location->getIndexFiles().empty())
		return (context.location->getIndexFiles());
	if (!context.server.getIndexFiles().empty())
		return (context.server.getIndexFiles());
	return (std::vector<std::string>(1, "index.html"));
}

// ファイルを返す、フォルダの一覧を返す、のどちらか（中身は StaticFile.cpp の ServeGet）。
HttpResponse HandleGet(const RequestContext& context)
{
	StaticTarget target;
	target.urlPath = context.path;
	target.root = RootFor(context.server, context.location);
	target.indexFiles = IndexFilesFor(context);
	target.autoindex = context.location && context.location->getAutoindex();
	return (ServeGet(target));
}

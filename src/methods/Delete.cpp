#include "Methods.hpp"
#include "HttpError.hpp"
#include "PathUtils.hpp"
#include "ResponseHelpers.hpp"
#include "config_parser/ServerConfig.hpp"
#include <cstdio>

static std::string TargetPathForDelete(const RequestContext& context)
{
	if (context.location && !context.location->getUploadDirectory().empty())
	{
		const std::string& locPath = context.location->getPath();
		if (context.path.size() > locPath.size())
		{
			std::string rel = context.path.substr(locPath.size());
			if (!rel.empty() && rel[0] != '/')
				rel = "/" + rel;
			return (JoinPath(context.location->getUploadDirectory(), rel));
		}
		return (context.location->getUploadDirectory());
	}
	return (JoinPath(RootFor(context.server, context.location), context.path));
}

HttpResponse HandleDelete(const RequestContext& context)
{
	const std::string fullPath = TargetPathForDelete(context);
	switch (ClassifyPath(fullPath))
	{
		case PathMissing:
			throw HttpError(404);
		case PathDirectory:
		case PathOther:
			throw HttpError(403);
		case PathFile:
			break;
	}
	if (std::remove(fullPath.c_str()) != 0)
		throw HttpError(403);
	return (HttpResponse(204));
}

#include "Methods.hpp"
#include "HttpError.hpp"
#include "HttpHeaderParser.hpp"
#include "PathUtils.hpp"
#include "ResponseHelpers.hpp"
#include "StringUtils.hpp"
#include "config_parser/ServerConfig.hpp"
#include <algorithm>
#include <ctime>
#include <fstream>
#include <sstream>
#include <unistd.h>

static std::string GenerateUploadName()
{
	static unsigned long sequence = 0;
	std::ostringstream name;
	name << "upload_" << std::time(NULL) << "_" << ++sequence;
	return (name.str());
}

static std::string SanitizeBasename(const std::string& rawName)
{
	std::string name = rawName;
	const std::size_t slash = name.find_last_of("/\\");
	if (slash != std::string::npos)
		name = name.substr(slash + 1);
	if (name.empty() || name == "." || name == "..")
		return ("");
	return (name);
}

static std::string ExtractBoundary(const std::string& contentType)
{
	const std::vector<std::string> parts = csplit(contentType, ';');
	if (parts.empty() || !EqualsIgnoreCase(strtrim(parts[0], " \t"), "multipart/form-data"))
		return ("");
	for (std::size_t i = 1; i < parts.size(); ++i)
	{
		const std::pair<std::string, std::string> kv = SplitAtFirst(strtrim(parts[i], " \t"), '=');
		if (!EqualsIgnoreCase(strtrim(kv.first, " \t"), "boundary"))
			continue;
		std::string value = strtrim(kv.second, " \t");
		if (value.size() >= 2 && value[0] == '"' && value[value.size() - 1] == '"')
			value = value.substr(1, value.size() - 2);
		return (value);
	}
	return ("");
}

static std::string ExtractDispositionFilename(const std::string& value)
{
	const std::vector<std::string> parts = csplit(value, ';');
	for (std::size_t i = 1; i < parts.size(); ++i)
	{
		const std::pair<std::string, std::string> kv = SplitAtFirst(strtrim(parts[i], " \t"), '=');
		if (!EqualsIgnoreCase(strtrim(kv.first, " \t"), "filename"))
			continue;
		std::string filename = strtrim(kv.second, " \t");
		if (filename.size() >= 2 && filename[0] == '"' && filename[filename.size() - 1] == '"')
			filename = filename.substr(1, filename.size() - 2);
		return (SanitizeBasename(filename));
	}
	return ("");
}

static bool ExtractMultipartPayload(const std::string& body, const std::string& boundary,
	std::string& payload, std::string& filename)
{
	const std::string delimiter = "--" + boundary;
	std::size_t cursor = 0;
	while (FindSubstring(body, delimiter, cursor, cursor))
	{
		cursor += delimiter.size();
		if (cursor + 2 <= body.size() && body.compare(cursor, 2, "--") == 0)
			break;
		if (cursor + 2 > body.size() || body.compare(cursor, 2, "\r\n") != 0)
			return (false);
		cursor += 2;
		std::size_t headerEnd;
		if (!FindSubstring(body, "\r\n\r\n", headerEnd, cursor))
			return (false);
		const std::size_t dataStart = headerEnd + 4;
		std::size_t dataEnd;
		if (!FindSubstring(body, "\r\n" + delimiter, dataEnd, dataStart))
			return (false);

		std::string partFilename;
		std::size_t lineStart = cursor;
		while (lineStart < headerEnd)
		{
			std::size_t lineEnd;
			if (!FindSubstring(body, "\r\n", lineEnd, lineStart) || lineEnd > headerEnd)
				lineEnd = headerEnd;
			HttpHeader header;
			if (ParseHttpHeaderField(body.substr(lineStart, lineEnd - lineStart), header)
				&& EqualsIgnoreCase(header.name, "Content-Disposition"))
				partFilename = ExtractDispositionFilename(header.value);
			lineStart = lineEnd + 2;
		}
		if (!partFilename.empty() || payload.empty())
		{
			payload = body.substr(dataStart, dataEnd - dataStart);
			filename = partFilename;
			if (!partFilename.empty())
				return (true);
		}
		cursor = dataEnd + 2;
	}
	return (!payload.empty());
}

static std::string RelativeUnderLocation(const std::string& urlPath, const std::string& locationPath)
{
	if (urlPath.size() <= locationPath.size())
		return ("");
	std::string rel = urlPath.substr(locationPath.size());
	if (!rel.empty() && rel[0] != '/')
		rel = "/" + rel;
	return (rel);
}

HttpResponse HandlePost(const RequestContext& context)
{
	if (!context.location || context.location->getUploadDirectory().empty())
		throw HttpError(403);
	const std::string& uploadDir = context.location->getUploadDirectory();
	if (ClassifyPath(uploadDir) != PathDirectory || access(uploadDir.c_str(), W_OK | X_OK) != 0)
		throw HttpError(403);

	std::string payload = context.request.body;
	std::string multipartFilename;
	const std::vector<HttpHeader>::const_iterator ct
		= std::find_if(context.request.headers.begin(), context.request.headers.end(), HeaderNamed("Content-Type"));
	if (ct != context.request.headers.end())
	{
		const std::string boundary = ExtractBoundary(ct->value);
		if (!boundary.empty())
		{
			std::string extracted;
			if (!ExtractMultipartPayload(context.request.body, boundary, extracted, multipartFilename))
				throw HttpError(400);
			payload = extracted;
		}
	}

	std::string relativePath = RelativeUnderLocation(context.path, context.location->getPath());
	if (relativePath.empty() || EndsWith(relativePath, "/"))
	{
		const std::string filename = multipartFilename.empty() ? GenerateUploadName() : multipartFilename;
		relativePath = (relativePath.empty() ? "/" : relativePath) + filename;
	}

	const std::string fullPath = JoinPath(uploadDir, relativePath);
	const PathKind existing = ClassifyPath(fullPath);
	if (existing == PathDirectory || existing == PathOther)
		throw HttpError(403);

	std::ofstream file(fullPath.c_str(), std::ios::out | std::ios::binary | std::ios::trunc);
	if (!file.is_open())
		throw HttpError(403);
	if (!payload.empty())
		file.write(payload.data(), static_cast<std::streamsize>(payload.size()));
	file.flush();
	if (!file.good())
		throw HttpError(500);

	const std::string createdUrl = JoinPath(context.location->getPath(), relativePath);
	HttpResponse response(201);
	response.SetHeader("Location", createdUrl);
	response.SetBody("Created: " + createdUrl + "\n", "text/plain");
	return (response);
}

#include "PathUtils.hpp"
#include "HttpError.hpp"
#include <algorithm>
#include <iterator>
#include <sstream>
#include <sys/stat.h>
#include <vector>

SegmentKind ClassifySegment(const std::string& segment)
{
	if (segment.empty() || segment == ".")
		return (SegmentSkip);
	if (segment == "..")
		return (SegmentParent);
	return (SegmentName);
}

bool EndsWith(const std::string& text, const std::string& suffix)
{
	return (text.size() >= suffix.size() && text.compare(text.size() - suffix.size(), suffix.size(), suffix) == 0);
}

std::string JoinPath(const std::string& root, const std::string& urlPath)
{
	if (EndsWith(root, "/"))
		return (root.substr(0, root.size() - 1) + urlPath);
	return (root + urlPath);
}

std::string NormalizePath(const std::string& path)
{
	std::vector<std::string> segments;
	std::istringstream stream(path);
	std::string segment;
	while (std::getline(stream, segment, '/'))
	{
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
	}
	std::ostringstream normalized;
	normalized << '/';
	std::copy(segments.begin(), segments.end(), std::ostream_iterator<std::string>(normalized, "/"));
	std::string result = normalized.str();
	// 最後の名前の後ろの / は、元のパスがフォルダを指していたときだけ残す（301 の判断に使う）
	const bool pointsToDirectory = EndsWith(path, "/") || EndsWith(path, "/.") || EndsWith(path, "/..");
	if (!segments.empty() && !pointsToDirectory)
		result.erase(result.size() - 1);
	return (result);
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

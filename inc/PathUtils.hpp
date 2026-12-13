#ifndef PATH_UTILS_HPP
# define PATH_UTILS_HPP

# include <string>

enum PathKind
{
	PathMissing,
	PathDirectory,
	PathFile,
	PathOther  // デバイスやソケットなど、配らないもの
};

// パスの1区切り（"/" と "/" の間）の種類。
enum SegmentKind
{
	SegmentSkip,    // 空（"//"）や "."
	SegmentParent,  // ".."
	SegmentName
};

SegmentKind ClassifySegment(const std::string& segment);

// stat() でディスク上の種類を調べる。
PathKind ClassifyPath(const std::string& path);

// "." と ".." を整理したパスを返す。root の外に出るなら HttpError(403) を投げる。
std::string NormalizePath(const std::string& path);

bool EndsWith(const std::string& text, const std::string& suffix);

// root の末尾の / と urlPath の先頭の / が重ならないようにつなぐ。
std::string JoinPath(const std::string& root, const std::string& urlPath);

#endif

#ifndef STATIC_FILE_HPP
# define STATIC_FILE_HPP

# include "HttpResponse.hpp"
# include <string>
# include <vector>

// GET で静的ファイルを返すための材料。location と server の設定から RequestHandler が決める。
struct StaticTarget
{
	std::string urlPath;                  // "." と ".." を整理済みのパス
	std::string root;                     // 使う root
	std::vector<std::string> indexFiles;  // フォルダのときに前から順に探すファイル名
	bool autoindex;                       // index がないとき一覧を出すか

	StaticTarget() : autoindex(false) {}
};

enum PathKind
{
	PathMissing,
	PathDirectory,
	PathFile,
	PathOther  // デバイスやソケットなど、配らないもの
};

// stat() でディスク上の種類を調べる。
PathKind ClassifyPath(const std::string& path);

// "." と ".." を整理したパスを返す。root の外に出るなら HttpError(403) を投げる。
std::string NormalizePath(const std::string& path);

// 返せないときは HttpError（404・403・500）を投げる。
HttpResponse ServeGet(const StaticTarget& target);

#endif

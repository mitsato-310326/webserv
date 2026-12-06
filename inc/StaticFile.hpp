#ifndef STATIC_FILE_HPP
# define STATIC_FILE_HPP

# include "HttpResponse.hpp"
# include <string>
# include <vector>

class ServerConfig;

// GET で静的ファイルを返すための材料。location と server の設定から RequestHandler が決める。
struct StaticTarget
{
	std::string urlPath;                  // デコード済みのパス（request.path）
	std::string root;                     // 使う root
	std::vector<std::string> indexFiles;  // フォルダのときに前から順に探すファイル名
	bool autoindex;                       // index がないとき一覧を出すか

	StaticTarget() : autoindex(false) {}
};

// "." と ".." を整理したパスを作る。root の外に出るなら false。
bool NormalizePath(const std::string& path, std::string& normalized);

HttpResponse ServeGet(const StaticTarget& target, const ServerConfig& server);

#endif

#ifndef CONFIGDEBUG_HPP
#define CONFIGDEBUG_HPP

#include <ostream>
#include <vector>
#include "ServerConfig.hpp"

// デバッグ用: パース結果の ServerConfig 配列を人が読める形で出力する
void printServerConfigs(const std::vector<ServerConfig> &servers, std::ostream &out);

#endif

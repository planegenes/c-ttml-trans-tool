#ifndef FTTMLTOOL_UTILS_MISC_H
#define FTTMLTOOL_UTILS_MISC_H

#include <QString>

#include <cstddef>
#include <string>

namespace tool::utils {
// 生成指定长度的随机字母数字串，字符集与源项目 ttml-tool 一致
// （0-9 A-Z a-z，对应 Rust rand 的 Alphanumeric 分布）。
std::string generateUniqueId(std::size_t len);

// 当前时间戳（毫秒）
long long timestampMillis();

// 源项目用于进程间通信的命名管道名
QString dbPipeName();
} // namespace tool::utils

#endif // FTTMLTOOL_UTILS_MISC_H

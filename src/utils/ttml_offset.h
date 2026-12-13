#ifndef FTTMLTOOL_UTILS_TTML_OFFSET_H
#define FTTMLTOOL_UTILS_TTML_OFFSET_H

#include <QString>

namespace tool::utils {
// 把 TTML 文本里所有 <key>="<时间码>" 形式的时间码整体平移。
// key 通常是 dur / begin / end。
//
// 实现照搬源项目 ttml-tool 的 offsetWithKey()：正序扫描收集所有待替换区间，
// 反转后逐个 replace，避免前面的替换导致后面的下标漂移。
// 时间码解析与格式化走 lyric 库的 LyricTime。
//
// 返回 false 表示文本结构异常（引号不配对）或存在无法解析的时间码，此时 text 内容不变。
[[nodiscard]] bool offsetTtmlAttribute(QString& text, const QString& key, qint64 offsetMilliseconds);

// 把 TTML 文本里所有 <key>="<时间码>" 按统一格式重写（不改数值）。
// 对应源项目 ttml-tool 的 formatTime()，参数直接透传给 LyricTime::toString。
[[nodiscard]] bool reformatTtmlAttribute(QString& text, const QString& key, bool toLong, bool toCenti, bool toDot);
} // namespace tool::utils

#endif // FTTMLTOOL_UTILS_TTML_OFFSET_H

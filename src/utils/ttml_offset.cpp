#include "ttml_offset.h"

#include "LyricTime.hpp"

#include <QList>

#include <algorithm>
#include <functional>
#include <tuple>

namespace tool::utils {
namespace {
// 扫描 key="<timecode>" 并对每个时间码应用 transformer，统一替换回文本。
// offsetTtmlAttribute 与 reformatTtmlAttribute 共用这段逻辑。
bool transformTimeCodes(QString& text,
                        const QString& key,
                        const std::function<QString(const LyricTime&)>& transformer) {
    // 待替换区间：<起始下标, 原长度, 新字符串>
    QList<std::tuple<int, int, QString>> replacements;

    const auto needle = QStringLiteral("%1=\"").arg(key);
    const auto valueStartOffset = needle.length();

    auto beginPos = text.indexOf(needle);
    while (beginPos != -1) {
        const auto endPos = text.indexOf(QLatin1Char('"'), beginPos + valueStartOffset);
        if (endPos <= beginPos) {
            return false;
        }

        const auto timeStr = text.mid(beginPos + valueStartOffset, endPos - beginPos - valueStartOffset);

        auto [time, success] = LyricTime::parse(timeStr);
        if (not success) {
            return false;
        }

        replacements.push_back({beginPos + valueStartOffset, endPos - beginPos - valueStartOffset, transformer(time)});

        beginPos = text.indexOf(needle, endPos);
    }

    // 从右往左替换，保证左侧下标仍然有效
    std::ranges::reverse(replacements);
    for (const auto& [index, length, str] : replacements) {
        text.replace(index, length, str);
    }

    return true;
}
} // namespace

bool offsetTtmlAttribute(QString& text, const QString& key, qint64 offsetMilliseconds) {
    return transformTimeCodes(text, key, [offsetMilliseconds](const LyricTime& parsed) {
        auto time = parsed; // LyricTime::offset 是非 const 成员，这里复制一份
        time.offset(offsetMilliseconds);
        return time.toString(false, false, true);
    });
}

bool reformatTtmlAttribute(QString& text, const QString& key, bool toLong, bool toCenti, bool toDot) {
    return transformTimeCodes(text, key, [toLong, toCenti, toDot](const LyricTime& parsed) {
        return parsed.toString(toLong, toCenti, toDot);
    });
}
} // namespace tool::utils

// 歌词编解码的空槽位实现。
//
// 真实实现不随本仓库分发；
// CMake 检测到它存在时会改用它，从而根本不编译本文件。
// 这个文件的作用只是保证「没有私有实现」的构建也能正常链接、运行。

#include "lyric_codec.h"

namespace tool::utils {
namespace {
constexpr auto kNotAvailable = "此构建未包含编解码实现";
}

QByteArray decodeKrc(const QByteArray& /*raw*/, QString* error) {
    if (error != nullptr) {
        *error = QString::fromUtf8(kNotAvailable);
    }
    return {};
}

QByteArray encodeKrc(const QString& /*text*/, QString* error) {
    if (error != nullptr) {
        *error = QString::fromUtf8(kNotAvailable);
    }
    return {};
}

QString decodeQrc(const QByteArray& /*raw*/, QString* error) {
    if (error != nullptr) {
        *error = QString::fromUtf8(kNotAvailable);
    }
    return {};
}

QByteArray encodeQrc(const QString& /*lyricContent*/) { return {}; }
} // namespace tool::utils

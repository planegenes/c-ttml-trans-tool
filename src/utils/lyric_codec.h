#ifndef FTTMLTOOL_UTILS_LYRIC_CODEC_H
#define FTTMLTOOL_UTILS_LYRIC_CODEC_H

#include <QByteArray>
#include <QString>

namespace tool::utils {
// ---------------------------------------------------------------------------
// 歌词编解码接口
//
// 注意：本模块的**实现**不随本仓库分发。
//   · 私有实现不随仓库分发（已被 .gitignore 排除）
//   · 仓库里提交的是 src/utils/lyric_codec_stub.cpp（空槽位）
//   · CMake 在配置阶段检测私有实现是否存在，存在就编它，否则编空槽位
// 两种情况下这四个函数的签名完全一致，调用方无需任何条件编译。
//
// 空槽位构建时，函数会返回空值并把 error 置为「此构建未包含…」，菜单项照常可见。
// ---------------------------------------------------------------------------

// 解密 KRC 字节流，返回 UTF-8 文本；失败返回空并把原因写入 error
[[nodiscard]] QByteArray decodeKrc(const QByteArray& raw, QString* error = nullptr);

// 把文本加密成 KRC 字节流；失败返回空并把原因写入 error
[[nodiscard]] QByteArray encodeKrc(const QString& text, QString* error = nullptr);

// 从 QRC 文件内容中取出歌词正文；失败返回空并把原因写入 error
[[nodiscard]] QString decodeQrc(const QByteArray& raw, QString* error = nullptr);

// 把歌词正文包装成标准 QRC 文件内容
[[nodiscard]] QByteArray encodeQrc(const QString& lyricContent);
} // namespace tool::utils

#endif // FTTMLTOOL_UTILS_LYRIC_CODEC_H

#ifndef FTTMLTOOL_UTILS_KRC_CODEC_CPP_HPP
#define FTTMLTOOL_UTILS_KRC_CODEC_CPP_HPP

// ---------------------------------------------------------------------------
// krc_codec.h 的 C++ 便利包装
//
// 核心接口是纯 C 的（krc_codec.h 里不出现 Qt 类型），这里负责：
//   · QByteArray ↔ 裸内存的转换
//   · 把 C 风格的错误串装进 QString
//   · 保证 ft_krc_* 分配的内存一定被 ft_krc_free 释放
// 全部 inline，没有额外的编译单元。
// ---------------------------------------------------------------------------

#include "krc_codec.h"

#include <QByteArray>
#include <QString>

namespace tool::utils {
namespace detail {
inline QString takeCodecError(const char* err) { return QString::fromUtf8(err); }
} // namespace detail

// 解密 KRC 字节流，返回 UTF-8 文本；失败返回空并把原因写入 error
inline QByteArray decodeKrc(const QByteArray& raw, QString* error = nullptr) {
    unsigned char* out = nullptr;
    int outLen = 0;
    char err[512] = {};

    if (ft_krc_decode(reinterpret_cast<const unsigned char*>(raw.constData()),
                      raw.size(),
                      &out,
                      &outLen,
                      err,
                      static_cast<int>(sizeof(err))) != 0) {
        if (error != nullptr) {
            *error = detail::takeCodecError(err);
        }
        return {};
    }

    const QByteArray result(reinterpret_cast<const char*>(out), outLen);
    ft_krc_free(out);
    return result;
}

// 把文本加密成 KRC 字节流；失败返回空并把原因写入 error
inline QByteArray encodeKrc(const QString& text, QString* error = nullptr) {
    const auto utf8 = text.toUtf8();

    unsigned char* out = nullptr;
    int outLen = 0;
    char err[512] = {};

    if (ft_krc_encode(reinterpret_cast<const unsigned char*>(utf8.constData()),
                      utf8.size(),
                      &out,
                      &outLen,
                      err,
                      static_cast<int>(sizeof(err))) != 0) {
        if (error != nullptr) {
            *error = detail::takeCodecError(err);
        }
        return {};
    }

    const QByteArray result(reinterpret_cast<const char*>(out), outLen);
    ft_krc_free(out);
    return result;
}
} // namespace tool::utils

#endif // FTTMLTOOL_UTILS_KRC_CODEC_CPP_HPP

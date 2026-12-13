#include "opencc_converter.h"

#include <QByteArray>
#include <QDebug>

namespace tool::utils {
OpenCCConverter::OpenCCConverter(BuiltinConfig config) {
    const auto result = opencc_create(config, &_handle);
    if (result == OpenCCResult::Success and _handle != nullptr) {
        _isValid = true;
    } else {
        qWarning() << "[opencc] 实例创建失败，错误码:" << static_cast<int>(result);
    }
}

OpenCCConverter::~OpenCCConverter() {
    if (_handle != nullptr) {
        opencc_destroy(_handle);
        _handle = nullptr;
    }
}

QString OpenCCConverter::convert(const QString& input) const {
    if (not _isValid) {
        return input;
    }

    const auto inputBytes = input.toUtf8();

    // opencc_convert 返回的字符串由库在堆上分配，必须用 opencc_free_string 释放
    char* converted = opencc_convert(_handle, inputBytes.constData());
    if (converted == nullptr) {
        qWarning() << "[opencc] 转换失败，返回原文";
        return input;
    }

    const auto result = QString::fromUtf8(converted);
    opencc_free_string(converted);
    return result;
}
} // namespace tool::utils

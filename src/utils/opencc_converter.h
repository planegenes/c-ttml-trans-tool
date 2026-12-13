#ifndef FTTMLTOOL_UTILS_OPENCC_CONVERTER_H
#define FTTMLTOOL_UTILS_OPENCC_CONVERTER_H

#include <QString>

#include "opencc.h"

namespace tool::utils {
// ferrous_opencc 的 C++ 包装，管理 OpenCCHandle 生命周期。
// 与源项目 ttml-tool 的 tool::utils::OpenCCConverter 等价。
//
// ferrous_opencc 是 Rust 实现的 OpenCC 静态库（ferrous_opencc.lib），
// 对外只有 opencc_create / opencc_convert / opencc_free_string / opencc_destroy 四个 C 函数。
class OpenCCConverter {
public:
    explicit OpenCCConverter(BuiltinConfig config);
    ~OpenCCConverter();

    OpenCCConverter(const OpenCCConverter&) = delete;
    OpenCCConverter& operator=(const OpenCCConverter&) = delete;
    OpenCCConverter(OpenCCConverter&&) = delete;
    OpenCCConverter& operator=(OpenCCConverter&&) = delete;

    // 转换失败或句柄无效时原样返回输入
    [[nodiscard]] QString convert(const QString& input) const;

    [[nodiscard]] bool isValid() const { return _isValid; }

private:
    OpenCCHandle* _handle{nullptr};
    bool _isValid{false};
};
} // namespace tool::utils

#endif // FTTMLTOOL_UTILS_OPENCC_CONVERTER_H

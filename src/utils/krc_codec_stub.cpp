// KRC 编解码的空槽位实现。
//
// 真实实现不随本仓库分发；CMake 在本地检测到私有实现时会改用它，
// 从而根本不编译本文件。
// 这个文件的作用只是保证「没有私有实现」的构建也能正常链接、运行。

#include "krc_codec.h"

#include <cstring>

namespace {
int notAvailable(char* err, int errLen, const char* message) {
    if (err != nullptr and errLen > 0) {
        std::strncpy(err, message, static_cast<size_t>(errLen) - 1);
        err[errLen - 1] = '\0';
    }
    return 1;
}
} // namespace

extern "C" {
int ft_krc_decode(
    const unsigned char* /*data*/, int /*len*/, unsigned char** /*out*/, int* /*outLen*/, char* err, int errLen) {
    return notAvailable(err, errLen, "此构建未包含 KRC 解码实现");
}

int ft_krc_encode(
    const unsigned char* /*data*/, int /*len*/, unsigned char** /*out*/, int* /*outLen*/, char* err, int errLen) {
    return notAvailable(err, errLen, "此构建未包含 KRC 编码实现");
}

void ft_krc_free(unsigned char* ptr) { (void) ptr; }
}

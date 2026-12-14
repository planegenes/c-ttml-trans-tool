#ifndef FTTMLTOOL_UTILS_KRC_CODEC_H
#define FTTMLTOOL_UTILS_KRC_CODEC_H

// ---------------------------------------------------------------------------
// KRC（酷狗歌词）加解密 —— 纯 C 接口
//
// 本头文件**不依赖任何 Qt 类型**，可以被纯 C 代码调用。
// C++ 调用方请改用 krc_codec_cpp.hpp 里的包装函数，那里会处理内存与编码。
//
// 注意：本模块的**实现**不随本仓库分发。
//   · 仓库里提交的是 src/utils/krc_codec_stub.cpp（空槽位）
//   · CMake 在配置阶段检测本地是否存在私有实现，有就编它，否则编空槽位
// 两种情况下函数签名完全一致，调用方无需任何条件编译。
// ---------------------------------------------------------------------------

#ifdef __cplusplus
extern "C" {
#endif

// 解密 KRC 字节流。
//   data / len      ：输入字节（KRC 原始文件内容）
//   out / out_len   ：成功时指向 malloc 分配的缓冲，调用方用 ft_krc_free 释放
//   err / err_len   ：失败时写入以 '\0' 结尾的原因，可为 NULL
// 返回 0 表示成功，非 0 表示失败。
int ft_krc_decode(const unsigned char* data, int len, unsigned char** out, int* out_len, char* err, int err_len);

// 把 UTF-8 文本加密成 KRC 字节流。参数语义同上。
int ft_krc_encode(const unsigned char* data, int len, unsigned char** out, int* out_len, char* err, int err_len);

// 释放 ft_krc_decode / ft_krc_encode 返回的缓冲
void ft_krc_free(unsigned char* ptr);

#ifdef __cplusplus
} // extern "C"
#endif

#endif // FTTMLTOOL_UTILS_KRC_CODEC_H

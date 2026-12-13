#include "misc.h"

#include <chrono>
#include <random>

namespace tool::utils {
std::string generateUniqueId(std::size_t len) {
    // 与源项目完全一致的字符集与分布：0-9 A-Z a-z
    static constexpr char kCharset[] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz";

    // thread_local：线程安全且只初始化一次
    thread_local std::mt19937 rng{std::random_device{}()};
    // sizeof(kCharset) 含结尾 '\0'，所以最大索引是 sizeof - 2
    thread_local std::uniform_int_distribution<std::size_t> dist(0, sizeof(kCharset) - 2);

    std::string result(len, '\0');
    for (std::size_t i = 0; i < len; ++i) {
        result[i] = kCharset[dist(rng)];
    }
    return result;
}

long long timestampMillis() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch())
        .count();
}

QString dbPipeName() { return QStringLiteral("C_TTML_TOOL"); }
} // namespace tool::utils

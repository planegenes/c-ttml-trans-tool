#ifndef FTTMLTOOL_UTILS_HTTP_CLIENT_H
#define FTTMLTOOL_UTILS_HTTP_CLIENT_H

#include <QByteArray>
#include <QString>
#include <QUrl>

namespace tool::utils {
// 同步网络请求结果，对应源项目 ttml-tool 的同名结构体
struct NetworkResponse {
    bool success{false};
    int statusCode{0};
    QString content;
    QString errorString;
    // 跟随重定向后的最终地址（Qt6 默认 NoLessSafeRedirectPolicy 会自动跟随）。
    // 用于从 QQ 音乐分享短链里直接读出 /songDetail/<songid>。
    QUrl finalUrl;
};

// 同步 HTTP POST：内部用 QNetworkAccessManager + QEventLoop 阻塞等待，超时后主动 abort()。
[[nodiscard]] NetworkResponse
httpPost(const QUrl& url, const QByteArray& data, const QString& contentType, int timeoutMs);

// 同步 HTTP GET，用于抓取分享短链落地页
[[nodiscard]] NetworkResponse httpGet(const QUrl& url, int timeoutMs);

// 给 GET/POST 设置一份浏览器 UA —— 部分站点会拒绝无 UA 或非浏览器的请求
void setHttpUserAgent(const QString& userAgent);

// 按 AppConfig 里的代理设置应用全局 QNetworkProxy（作用于所有 QNetworkAccessManager）。
// 应在启动时以及修改代理配置后调用。
void applyProxyFromConfig();
} // namespace tool::utils

#endif // FTTMLTOOL_UTILS_HTTP_CLIENT_H

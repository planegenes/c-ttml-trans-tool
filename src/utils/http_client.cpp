#include "http_client.h"

#include <QEventLoop>
#include <QNetworkAccessManager>
#include <QNetworkProxy>
#include <QNetworkProxyFactory>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QTimer>

#include "../config/app_config.h"

namespace tool::utils {
namespace {
// 默认伪装成桌面 Chrome：QQ 音乐那个落地页对非浏览器 UA 会返回 500
QString g_userAgent = QStringLiteral("Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 (KHTML, like Gecko) "
                                     "Chrome/120.0.0.0 Safari/537.36");

// GET / POST 共用的阻塞等待逻辑
NetworkResponse execute(QNetworkReply* reply, int timeoutMs) {
    NetworkResponse response;

    QEventLoop loop;
    QTimer timer;
    timer.setSingleShot(true);

    QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
    QObject::connect(&timer, &QTimer::timeout, &loop, [&loop, reply]() {
        loop.quit();
        reply->abort();
    });

    timer.start(timeoutMs);
    loop.exec();

    // 超时时 timer 已失活
    if (not timer.isActive()) {
        response.errorString = QStringLiteral("Request timeout");
        reply->deleteLater();
        return response;
    }

    if (reply->error() != QNetworkReply::NoError) {
        response.errorString = reply->errorString();
        reply->deleteLater();
        return response;
    }

    response.success = true;
    response.statusCode = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    response.finalUrl = reply->url();
    response.content = QString::fromUtf8(reply->readAll());
    reply->deleteLater();

    return response;
}
} // namespace

void setHttpUserAgent(const QString& userAgent) {
    if (not userAgent.isEmpty()) {
        g_userAgent = userAgent;
    }
}

NetworkResponse httpPost(const QUrl& url, const QByteArray& data, const QString& contentType, int timeoutMs) {
    if (not url.isValid()) {
        NetworkResponse response;
        response.errorString = QStringLiteral("Invalid URL");
        return response;
    }

    QNetworkAccessManager manager;
    QNetworkRequest request(url);
    request.setHeader(QNetworkRequest::ContentTypeHeader, contentType);
    request.setHeader(QNetworkRequest::UserAgentHeader, g_userAgent);

    return execute(manager.post(request, data), timeoutMs);
}

NetworkResponse httpGet(const QUrl& url, int timeoutMs) {
    if (not url.isValid()) {
        NetworkResponse response;
        response.errorString = QStringLiteral("Invalid URL");
        return response;
    }

    QNetworkAccessManager manager;
    QNetworkRequest request(url);
    request.setHeader(QNetworkRequest::UserAgentHeader, g_userAgent);
    // 显式要求跟随重定向，避免依赖 Qt 的默认策略
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);

    return execute(manager.get(request), timeoutMs);
}
} // namespace tool::utils

namespace tool::utils {
void applyProxyFromConfig() {
    const auto& config = AppConfig::instance();
    const auto mode = config.proxyMode();

    if (mode == QLatin1String("none")) {
        QNetworkProxyFactory::setUseSystemConfiguration(false);
        QNetworkProxy::setApplicationProxy(QNetworkProxy(QNetworkProxy::NoProxy));
        return;
    }

    if (mode == QLatin1String("manual")) {
        const QUrl url(config.proxyUrl());
        if (not url.isValid() or url.host().isEmpty()) {
            // 地址无效时退回跟随系统，避免断网
            QNetworkProxy::setApplicationProxy(QNetworkProxy(QNetworkProxy::DefaultProxy));
            QNetworkProxyFactory::setUseSystemConfiguration(true);
            return;
        }
        const auto scheme = url.scheme().toLower();
        auto type = QNetworkProxy::HttpProxy;
        if (scheme == QLatin1String("socks5") or scheme == QLatin1String("socks5h")) {
            type = QNetworkProxy::Socks5Proxy;
        }
        const auto port = url.port(type == QNetworkProxy::Socks5Proxy ? 1080 : 80);
        QNetworkProxy proxy(type, url.host(), static_cast<quint16>(port));
        if (not url.userName().isEmpty()) {
            proxy.setUser(url.userName());
            proxy.setPassword(url.password());
        }
        QNetworkProxyFactory::setUseSystemConfiguration(false);
        QNetworkProxy::setApplicationProxy(proxy);
        return;
    }

    // system：显式启用系统配置，避免只设置 DefaultProxy 却没有查询系统代理。
    QNetworkProxy::setApplicationProxy(QNetworkProxy(QNetworkProxy::DefaultProxy));
    QNetworkProxyFactory::setUseSystemConfiguration(true);
}
} // namespace tool::utils

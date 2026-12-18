#include "app_config.h"

#include <QCoreApplication>
#include <QDir>

namespace {
QString settingsFilePath() {
    // 源项目写的是裸文件名 "settings.ini"，依赖工作目录；
    // 这里锚定到 exe 同级目录，保证双击启动与从终端启动读到同一份配置。
    return QDir(QCoreApplication::applicationDirPath()).filePath(QStringLiteral("settings.ini"));
}
} // namespace

AppConfig& AppConfig::instance() {
    static AppConfig config;
    return config;
}

AppConfig::AppConfig() : _settings(settingsFilePath(), QSettings::IniFormat) {
    // Qt6 的 INI 后端固定 UTF-8，不需要（也没有）setIniCodec
}

bool AppConfig::hasGithubId() const {
    return _settings.contains(QStringLiteral("github_id")) and
           not _settings.value(QStringLiteral("github_id")).toString().isEmpty();
}

QString AppConfig::githubId() const { return _settings.value(QStringLiteral("github_id")).toString(); }

void AppConfig::setGithubId(const QString& id) {
    _settings.setValue(QStringLiteral("github_id"), id);
    _settings.sync();
}

QString AppConfig::proxyMode() const {
    const auto mode = _settings.value(QStringLiteral("proxy_mode")).toString();
    return mode.isEmpty() ? QStringLiteral("system") : mode;
}

void AppConfig::setProxyMode(const QString& mode) {
    _settings.setValue(QStringLiteral("proxy_mode"), mode);
    _settings.sync();
}

QString AppConfig::proxyUrl() const { return _settings.value(QStringLiteral("proxy_url")).toString(); }

void AppConfig::setProxyUrl(const QString& url) {
    _settings.setValue(QStringLiteral("proxy_url"), url);
    _settings.sync();
}

QString AppConfig::filePath() const { return _settings.fileName(); }

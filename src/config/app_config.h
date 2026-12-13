#ifndef FTTMLTOOL_CONFIG_APP_CONFIG_H
#define FTTMLTOOL_CONFIG_APP_CONFIG_H

#include <QSettings>
#include <QString>

// settings.ini 的封装，对应源项目 ttml-tool 的 MainWindow::_config。
//
// 与源项目的差异：源项目用的是相对路径 "settings.ini"（跟随进程工作目录），
// 从不同目录启动会读写到不同的文件；这里固定在 exe 同级目录。
class AppConfig {
public:
    static AppConfig& instance();

    bool hasGithubId() const;
    QString githubId() const;
    void setGithubId(const QString& id);

    QString filePath() const;

private:
    AppConfig();
    ~AppConfig() = default;
    AppConfig(const AppConfig&) = delete;
    AppConfig& operator=(const AppConfig&) = delete;
    AppConfig(AppConfig&&) = delete;
    AppConfig& operator=(AppConfig&&) = delete;

    QSettings _settings;
};

#endif // FTTMLTOOL_CONFIG_APP_CONFIG_H

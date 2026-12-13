#include <QApplication>
#include <QDebug>
#include <QIcon>
#include <QStyle> // QApplication::style() 返回 QStyle*，<QStyleFactory> 只做前向声明
#include <QStyleFactory>

#include <windows.h>

#include "ElaApplication.h"

#include "mainwindow.h"

namespace {
// 单实例互斥量。Global\ 前缀保证多用户 / 远程桌面会话下也唯一，
// 否则同一用户开两个 session 时互斥量不互斥。
constexpr auto kSingleInstanceMutex = L"Global\\F-TTML-Tool-SingleInstance";
} // namespace

int main(int argc, char* argv[]) {
    // 1) 先占住互斥量，判断是否已有实例在跑
    HANDLE mutex = CreateMutexW(nullptr, FALSE, kSingleInstanceMutex);
    const bool alreadyRunning = (GetLastError() == ERROR_ALREADY_EXISTS);

    if (alreadyRunning) {
        // 此时还没构造 QApplication，用 Windows 原生弹窗最省事，
        // 也避免了为了一句提示去初始化整套 Qt / Ela。
        MessageBoxW(nullptr, L"程序已经在运行中，请勿重复启动。", L"F-TTML-Tool", MB_OK | MB_ICONINFORMATION);
        if (mutex != nullptr) {
            CloseHandle(mutex);
        }
        return 0;
    }

    QApplication a(argc, argv);

    // eApp 是 ElaApplication::getInstance() 的宏
    // 必须在 QApplication 构造之后、任何 Ela 窗口构造之前调用
    eApp->init();

    qInfo() << "[F-TTML-Tool] Qt runtime =" << QT_VERSION_STR << "| style =" << QApplication::style()->objectName();

    MainWindow w;
    w.setWindowIcon(QIcon(QStringLiteral(":/favicon.ico")));
    w.show();

    const int result = a.exec();

    // 正常退出时释放互斥量句柄
    if (mutex != nullptr) {
        CloseHandle(mutex);
    }

    return result;
}

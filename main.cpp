#include <QApplication>
#include <QDebug>
#include <QStyle>          // QApplication::style() 返回 QStyle*，<QStyleFactory> 只做前向声明
#include <QStyleFactory>

#include "ElaApplication.h"

#include "mainwindow.h"

int main(int argc, char* argv[])
{
    QApplication a(argc, argv);

    // eApp 是 ElaApplication::getInstance() 的宏
    // 必须在 QApplication 构造之后、任何 Ela 窗口构造之前调用
    eApp->init();

    qInfo() << "[F-TTML-Tool] Qt runtime =" << QT_VERSION_STR
            << "| compiled with =" << QT_VERSION_STR
            << "| style =" << QApplication::style()->objectName();

    MainWindow w;
    w.show();
    return a.exec();
}

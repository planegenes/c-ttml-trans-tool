#ifndef FTTMLTOOL_MAINWINDOW_H
#define FTTMLTOOL_MAINWINDOW_H

#include "ElaWindow.h"

// 继承 ElaWindow 即可获得无边框窗口 + 自绘标题栏 + 左侧导航栏
class MainWindow : public ElaWindow
{
    Q_OBJECT
public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow() override;

private:
    void initPageBasic();   // 普通控件页面
    void initPageTabBar();  // ElaTabBar 页面（该组件会碰 Qt 私有 API，重点验证）
};

#endif // FTTMLTOOL_MAINWINDOW_H

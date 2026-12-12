#include "mainwindow.h"

#include "ElaPushButton.h"
#include "ElaTabBar.h"
#include "ElaTabWidget.h"
#include "ElaText.h"

#include <QDebug>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QWidget>

MainWindow::MainWindow(QWidget* parent)
    : ElaWindow(parent)
{
    setWindowTitle("F-TTML-Tool - 环境验证");
    resize(1200, 760);
    setMinimumSize(960, 640);

    setUserInfoCardTitle("F-TTML-Tool");
    setUserInfoCardSubTitle(QStringLiteral("ElaWidgetTools V3 / Qt ") + QT_VERSION_STR);

    initPageBasic();
    initPageTabBar();
}

MainWindow::~MainWindow() = default;

void MainWindow::initPageBasic()
{
    auto* page = new QWidget(this);
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(24, 24, 24, 24);
    layout->setSpacing(16);

    layout->addWidget(new ElaText(QStringLiteral("ElaWidgetTools V3 已成功链接"), 20, page));

    auto* tip = new ElaText(
        QStringLiteral("看到这一页说明：submodule 引入、Qt6::WidgetsPrivate shim、AUTOMOC 均已生效。"), page);
    tip->setIsWrapAnywhere(true);
    layout->addWidget(tip);

    auto* btn = new ElaPushButton(QStringLiteral("点我验证信号槽"), page);
    layout->addWidget(btn);
    connect(btn, &ElaPushButton::clicked, this, [this]() {
        qInfo() << "[F-TTML-Tool] ElaPushButton clicked, window =" << windowTitle();
    });

    layout->addStretch();
    addPageNode(QStringLiteral("基础控件"), page);
}

void MainWindow::initPageTabBar()
{
    auto* page = new QWidget(this);
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(24, 24, 24, 24);
    layout->setSpacing(16);

    layout->addWidget(new ElaText(QStringLiteral("ElaTabBar（直取 QTabBarPrivate，Qt 6.7 兼容性风险点）"), page));

    auto* tabBar = new ElaTabBar(page);
    tabBar->addTab(QStringLiteral("标签一"));
    tabBar->addTab(QStringLiteral("标签二"));
    tabBar->addTab(QStringLiteral("标签三"));
    layout->addWidget(tabBar);

    layout->addWidget(new ElaText(QStringLiteral("ElaTabWidget"), page));

    auto* tabWidget = new ElaTabWidget(page);
    auto* content1 = new ElaText(QStringLiteral("页面 A 内容"), tabWidget);
    auto* content2 = new ElaText(QStringLiteral("页面 B 内容"), tabWidget);
    tabWidget->addTab(content1, QStringLiteral("页面 A"));
    tabWidget->addTab(content2, QStringLiteral("页面 B"));
    layout->addWidget(tabWidget);

    layout->addStretch();
    addPageNode(QStringLiteral("标签栏"), page);
}

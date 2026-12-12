#pragma once

// ---------------------------------------------------------------------------
// ElaWidgetTools × Qt 6.7 兼容层
//
// 现象：编译 third_party/ElaWidgetTools/ElaWidgetTools/private/ElaAppBarPrivate.cpp
//       时报
//         ElaAppBarPrivate.h(63): error C2079: "_maxButtonHoverPos" 使用未定义的 class "QPoint"
//         ElaAppBarPrivate.h(69): error C2027: 使用了未定义类型 "QPoint"
//       后续 QEnterEvent / QHoverEvent 的报错全部是这条的级联。
//
// 根因：上游有 9 个 private 头直接使用 QPoint/QRect/QSize 等类型，却没有 include
//       对应的 Qt 头文件：
//         private/ElaAppBarPrivate.h      private/ElaApplicationPrivate.h
//         private/ElaFlowLayoutPrivate.h  private/ElaMenuPrivate.h
//         private/ElaSuggestBoxPrivate.h  private/ElaTabWidgetPrivate.h
//         private/ElaTeachingTipPrivate.h private/ElaToolButtonPrivate.h
//         private/ElaWindowPrivate.h
//       它们只 include 了 "ElaPropertyMacro.h"（QSharedPointer + qglobal）与
//       "ElaWidgetToolsDef.h"（QObject），这两个都不带 QPoint。Qt 6.6 及以前靠
//       别处的间接包含侥幸通过，Qt 6.7 的头文件传递关系变化后就断了。
//       这也是上游 ElaWidgetTools 顶层 CMakeLists.txt 里
//         if (QT_VERSION VERSION_GREATER 6.7.0) message(FATAL_ERROR ...)
//       这道闸门背后的真实原因之一。
//
// 本文件由 CMake 以「强制预包含」（MSVC 的 /FI、GCC/Clang 的 -include）注入到
// ElaWidgetTools 的每一个编译单元，因此**不需要修改 submodule 内的任何源码**。
// ---------------------------------------------------------------------------

#include <QPoint>
#include <QPointF>
#include <QRect>
#include <QRectF>
#include <QSize>
#include <QSizeF>
#include <QString>
#include <QWidget>

// 第二批：同样属于「用了但自身没 include」的类型。
// 典型例子：private/ElaThemePrivate.cpp 第 64 行
//     QDataStream stream(&key, QIODevice::WriteOnly);
// 该文件只 include 了 <QDataStream>，而 Qt 6.7 的 qdatastream.h 对 QIODevice
// 只有前向声明，于是报
//     error C2027: 使用了未定义类型"QIODevice"
//     error C2065: "WriteOnly": 未声明的标识符
#include <QIODevice>
#include <QFile>
#include <QDir>
#include <QBuffer>
#include <QDataStream>

// 绘制相关：全库有 106 处用 QPainter、49 处用 QColor、46 处用 QFont，
// 显式 include 的数量远小于使用数量，同样依赖间接包含。
#include <QPainter>
#include <QPainterPath>
#include <QColor>
#include <QFont>
#include <QPixmap>
#include <QImage>

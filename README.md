# F-TTML-Tool

基于 Qt 6.7 Widgets 与 [ElaWidgetTools](https://github.com/Liniyous/ElaWidgetTools) V3 的 TTML 歌词工具。

当前是**最小验证骨架**：验证了 ElaWidgetTools V3 能在 Qt 6.7.1 静态构建下编译、链接并正常运行，尚未实现业务功能。

## 技术栈

| 项 | 取值 |
|---|---|
| 语言标准 | C++23（应用层）/ C++17（ElaWidgetTools，兼容其源码） |
| UI 框架 | ElaWidgetTools V3（`d489319`，FluentUI 风格 Qt Widgets 组件库） |
| Qt | 6.7.1 **静态**构建 `D:\Qt\6.7.1-static` |
| 编译器 | MSVC（VS 2022 14.44 或 VS 2019 14.29 均可） |
| 构建 | CMake ≥ 3.21 + Ninja |
| 链接形态 | Qt 与 ElaWidgetTools 全部静态进 exe，产物为单个 `F-TTML-Tool.exe` |

## 目录结构

```
F-TTML-Tool/
├── CMakeLists.txt              构建入口（含 Qt 6.7 兼容层与 shim）
├── main.cpp                    eApp->init() 与窗口启动
├── mainwindow.h/.cpp           最小验证界面（ElaWindow + ElaTabBar + ElaTabWidget）
├── compat/
│   └── ela_qt67_force_include.h  强制预包含的 Qt 6.7 兼容头
├── docs/
│   └── qt67-compat.md          与 Qt 6.7 / 静态构建相关的全部踩坑记录
└── third_party/
    └── ElaWidgetTools/         git submodule，不修改其源码
```

## 构建

### CLion

1. `git clone --recurse-submodules <repo>` 或 `git submodule update --init --recursive`
2. CMake 配置里指定 Qt 前缀（或让 CLion 的 Qt 设置指向 `D:\Qt\6.7.1-static`）
3. 构建类型用 **Release** 或 **RelWithDebInfo** —— 静态 Qt 只提供 Release 库，`Debug` 会找不到 `Qt6Widgetsd.lib`

### 命令行（PowerShell 7）

```powershell
# Ninja 生成器不会自动注入 MSVC 的头文件与库路径，必须先进开发者环境
cmd /c """D:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat"" && cmake -S F:\Qt\F-TTML-Tool -B F:\Qt\F-TTML-Tool\build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=D:/Qt/6.7.1-static"

cmd /c """D:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat"" && cmake --build F:\Qt\F-TTML-Tool\build --parallel 12"
```

## 分发

产物 `F-TTML-Tool.exe`（约 23 MB）不依赖任何 Qt DLL，但仍依赖 MSVC 运行库：

```
MSVCP140.dll  MSVCP140_1.dll  VCRUNTIME140.dll  VCRUNTIME140_1.dll
```

两种分发方式二选一：

1. 让用户安装 `vc_redist.x64.exe`（`D:\Qt\vcredist\` 下有现成安装包）
2. app-local：从 `VS安装目录\VC\Redist\MSVC\<版本>\x64\Microsoft.VC143.CRT\` 复制上述 4 个 DLL 到 exe 同目录

UCRT（`api-ms-win-crt-*.dll`）从 Windows 10 起属于系统组件，无需分发。

## 协议

本项目以 **GPL-3.0** 发布，见 [LICENSE](LICENSE)。

第三方组件：

| 组件 | 协议 | 说明 |
|---|---|---|
| [ElaWidgetTools](https://github.com/Liniyous/ElaWidgetTools) | MIT | submodule 引入，其 LICENSE 随 submodule 一同分发 |

## Qt 6.7 兼容性

ElaWidgetTools V3 官方只声明支持 Qt ≤ 6.7.0（且排除 6.5.3~6.6.1），推荐 5.15.2 / 6.6.2 / 6.6.3。本项目在 Qt 6.7.1 上通过CMake 层面的兼容处理跑通，**未修改 submodule 任何源码**。

完整的原因分析、改动位置与验证结果见 [docs/qt67-compat.md](docs/qt67-compat.md)。

需要留意的风险：`ElaTabBar` 直接强转 `QTabBarPrivate`，依赖 Qt 私有实现布局。当前在 Qt 6.7.1 上实测正常，但**升级 Qt 小版本后必须重新验证标签栏与无边框窗口行为**。

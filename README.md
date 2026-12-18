# F-TTML-Tool

<p align="center">
<img src="https://img.shields.io/badge/C%2B%2B-23-00599C?logo=cplusplus"/>
<img src="https://img.shields.io/badge/Qt-6.7.1-41CD52?logo=Qt&logoColor=f5f5f5"/>
<img src="https://img.shields.io/badge/CMake-3.24-064F8C?logo=cmake"/>
<img src="https://img.shields.io/badge/UI-ElaWidgetTools-blueviolet"/>
<img src="https://img.shields.io/badge/Platform-Windows-blue"/>
<img src="https://img.shields.io/badge/License-GPL--3.0-red"/>
</p>

一个基于 C++ / Qt Widgets 的 TTML 歌词工具，UI 使用 [ElaWidgetTools](https://github.com/Liniyous/ElaWidgetTools) 的 FluentUI 风格组件。

本项目是 [c-ttml-trans-tool](https://github.com/planegenes/c-ttml-trans-tool) 的 UI 重构版：业务逻辑与歌词格式处理沿用原项目，界面层整体迁移到 ElaWidgetTools。

> **分支说明**：本代码位于 `ElaWidget` 分支（也是仓库的默认分支）。
> 仓库里其余分支 `alpha` / `beta` / `release` 属于原版 c-ttml-trans-tool，与本项目的 UI 无关。

## 功能

### 导入

| 来源 | 状态 |
|---|---|
| 从 TTML 文件 | ✅ |
| 从剪贴板 | ✅ |
| 从网络链接（HTTP/HTTPS，10 秒超时） | ✅ |
| 拖放 `.ttml` 文件到编辑区 | ✅ |
| 从其它文件（LYS / QRC / YRC / KRC） | ✅（解析为 TTML 写入编辑器；自动读取同名翻译/音译副文件） |

### 导出与复制

十种格式全部支持「导出到文件」与「复制到剪贴板」：

```
TTML · AMLL · ASS · LRC · SPL · LYS · QRC · YRC · KRC · TXT
```

- KRC 导出可分别选择翻译和音译语言（或不导出），逐字音译写入内嵌的 `language` 数据
- LRC 可额外选择音译或翻译语言一并写入
- LYS / YRC 会按需生成 `<主文件名>_trans.lrc` 翻译副文件
- QRC 会按需生成 `.translrc` 与 `.romaqrc` 两个副文件，每项都可选「不导出」

### 工具

| 功能 | 说明 |
|---|---|
| 时间轴偏移 | 对 `dur` / `begin` / `end` 三组时间码整体平移，单位毫秒 |
| 压缩 | 去除 TTML 的结构冗余，压缩后恢复滚动位置 |
| 繁简转换 | 简转繁 / 繁转简：优先与 TTML 里现成的简繁翻译互换（逐字按时间戳、逐行按字符，并交换 `xml:lang`）；没有对应翻译时回退 OpenCC 整段转换 |
| 格式化时间戳 | 统一时间码写法（前导位数 / 毫秒或厘秒 / 分隔符） |
| 移除标注 | 清除注音（ruby） |
| 翻译/音译转逐行 | 把块级翻译展开成逐行格式 |

### 元数据

| 功能 | 说明 |
|---|---|
| 复制预设元数据 | 生成 Markdown 正文（歌名 / 作者 / 专辑 / 各平台 ID） |
| 复制扩展元数据 | 生成 Markdown 表格 |
| 复制作词 | 生成创作者表格 |
| 查询另一 Qmid | 由 songid 或 songmid 查询另一种 ID |
| 从分享链接查询 | 解析 QQ 音乐分享短链，取出 songid / songmid / 歌名 |

### 歌词编解码

菜单「歌词编解码」下两项：

| 功能 | 说明 |
|---|---|
| KRC 解码 | 解密 `.krc`，明文写到源文件旁的 `<原名>.decode.krc`（不进编辑器） |
| KRC 编码 | 从文件读取明文，加密为 `<原名>.encode.krc` |

两项都是纯文件操作，不经过编辑器：解码是「选加密文件 → 生成 `*.decode.krc`」，
编码是「选 `*.decode.krc`（或任意明文文件）→ 生成 `*.encode.krc`」。

> KRC 加解密的**实现**不随本仓库分发。仓库里只提交接口头文件与空槽位实现；
> CMake 在配置阶段检测本地是否有私有实现并二选一。缺少私有实现时，
> 对应菜单仍可见，点击会提示「此构建未包含 KRC 实现」。

### 配置

`Github ID` 保存在 exe 同目录的 `settings.ini`，供「生成文件名」「复制生成命令」使用。

「代理方式」支持不使用、跟随系统（默认）、手动；「代理链接」支持 `http://主机:端口` 与 `socks5://主机:端口`。设置保存为 `proxy_mode` / `proxy_url`，立即应用于网络链接导入和 QQ 音乐查询。取消输入不会修改已有地址，留空确认可以清除地址。

「复制生成命令」生成的 PowerShell 会通过命名管道 `C_TTML_TOOL` 从本程序读取编辑器内容，写入 `raw-lyrics/<时间戳>-<github_id>-<随机串>.ttml`。

## 构建

### 环境要求

| 项 | 版本 |
|---|---|
| Qt | 6.7.1 **静态**构建（`D:\Qt\6.7.1-static`） |
| 编译器 | MSVC（VS 2022 或 VS 2019） |
| CMake | ≥ 3.21（实测 3.24.2） |
| 构建工具 | Ninja |

本项目的静态构建细节、Qt 6.7 兼容处理见 [AGENTS.md](AGENTS.md)。

> 构建类型必须用 **Release** 或 **RelWithDebInfo** —— 静态 Qt 只提供 Release 库，`Debug` 会找不到 `Qt6Widgetsd.lib`。

### 命令

```powershell
# 仓库默认分支就是 ElaWidget，普通 clone 即可；显式指定更稳妥
git clone --recurse-submodules -b ElaWidget git@github.com:planegenes/c-ttml-trans-tool.git F-TTML-Tool
cd F-TTML-Tool

cmd /c """D:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat"" && cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=D:/Qt/6.7.1-static"
cmd /c """D:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat"" && cmake --build build --parallel 12"
```

`--recurse-submodules` 不能省，否则 `third_party/` 下两个目录为空，CMake 会在配置阶段报「缺少子模块」。

`vcvars64.bat` 那层不能省：Ninja 生成器不会自动注入 MSVC 的头文件与库搜索路径。

### 代码格式化

规则由仓库根目录的 `.clang-format` 决定（行尾固定 LF，大括号在行尾）：

```powershell
# 格式化单个文件
clang-format -i --style=file src\utils\misc.cpp

# 格式化整个 src 目录
Get-ChildItem src -Recurse -File | Where-Object { $_.Extension -in '.cpp','.h' } |
    ForEach-Object { clang-format -i --style=file $_.FullName }
```

或在 CLion 里勾上 `Settings → Editor → Code Style → Enable ClangFormat`，让 IDE 直接使用这份配置（而不是它自己的 Code Style）。

## 分发

产物是单个 `F-TTML-Tool.exe`，不依赖任何 Qt DLL，但依赖 MSVC 运行库：

```
MSVCP140.dll  MSVCP140_1.dll  VCRUNTIME140.dll  VCRUNTIME140_1.dll
```

二选一：

1. 让用户安装 `vc_redist.x64.exe`
2. 从 `VS安装目录\VC\Redist\MSVC\<版本>\x64\Microsoft.VC143.CRT\` 复制上述 4 个 DLL 到 exe 同目录

UCRT（`api-ms-win-crt-*.dll`）从 Windows 10 起属于系统组件，无需分发。

## 第三方组件与许可

本项目以 **GPL-3.0** 发布，见 [LICENSE](LICENSE)。

| 组件 | 许可 | 用途 | 引入方式 |
|---|---|---|---|
| [ElaWidgetTools](https://github.com/Liniyous/ElaWidgetTools) | MIT | FluentUI 风格的 Qt Widgets 组件库 | 子模块，LICENSE 随子模块分发 |
| [LyricParser](https://github.com/planegenes/ttml-cpp-qt-parser) | LGPL-3.0 | TTML 解析与十种歌词格式导出 | 子模块，LICENSE 随子模块分发 |
| [ferrous-opencc](https://github.com/apoint123/ferrous-opencc) | Apache-2.0 | 简繁转换（Rust 实现的 OpenCC） | 预编译静态库，见 [LICENSE](third_party/ferrous_opencc/LICENSE-Apache-2.0.txt) |
| [Sarasa Mono SC](https://github.com/be5invis/Sarasa-Gothic) | SIL OFL 1.1 | 编辑器等宽字体 | 打包进 qrc，见 [LICENSE](resources/fonts/LICENSE-Sarasa.txt) |

上述许可均与 GPL-3.0 兼容。

## 致谢

- **[ElaWidgetTools](https://github.com/Liniyous/ElaWidgetTools)** —— 整个界面层的组件与视觉基础，包括无边框窗口、菜单、对话框与主题系统
- **[Sarasa Gothic / Sarasa Mono SC](https://github.com/be5invis/Sarasa-Gothic)** —— 由 Renzhi Li（Belleve Invis）主导开发的开源等宽字体，本项目将其作为编辑器字体打包分发。该字体以 SIL Open Font License 1.1 授权，版权归 Renzhi Li 及 Inter、Adobe、Google 等项目贡献者所有
- **[LyricParser](https://github.com/planegenes/ttml-cpp-qt-parser)** —— TTML 解析与全部歌词格式的编解码实现
- **[ferrous-opencc](https://github.com/apoint123/ferrous-opencc)** —— 提供简繁转换能力
- **[Lyricify](https://github.com/WXRIW/Lyricify-App)** —— 其[歌词格式文档](https://github.com/WXRIW/Lyricify-App/blob/main/docs/Lyricify%204/Lyrics.md)是 LYS / YRC / QRC 等格式规范的重要参考

## 开发约定

接手本项目（或让 AI agent 修改代码）之前，请先读 [AGENTS.md](AGENTS.md)。
其中记录了那些不看代码就会踩坑的事情：ElaWindow 的堆栈层级、不能用原生 Qt 对话框、
`parse()` 缓存的失效时机、`baseName()` 的截断陷阱、静态 Qt 的相关限制等。

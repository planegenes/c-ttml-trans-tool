# F-TTML-Tool 项目约定

本文件写给后续维护者（包括 AI agent）。记录那些**不看代码就会踩坑**的事情。

---

## 一、绝对不要改的地方

### 1.1 两个 submodule 的修改边界

两者都是 submodule，但权限不同：

| submodule | 能否修改 | 说明 |
|---|---|---|
| `third_party/ElaWidgetTools` | ❌ **一个字节都不要改** | 第三方库（MIT）。所有适配都放在主仓库的 `CMakeLists.txt`、`compat/`、`src/` 里，这样 `git submodule update` 不会冲突 |
| `third_party/LyricParser` | ✅ 可以改 | 本项目作者自己的库（LGPL-3.0）。歌词格式或 ASS 输出有需求时可直接修改 |

修改 LyricParser 的完整流程（缺一步别人 clone 下来就拿不到新代码）：

```powershell
cd F:\Qt\F-TTML-Tool\third_party\LyricParser
git checkout master          # submodule 经常处在 detached HEAD，提交前先确认
git add <改动文件>
git commit -m "..."
git push origin master

cd F:\Qt\F-TTML-Tool
git add third_party/LyricParser   # 更新 gitlink
git commit -m "chore(deps): ..."
```

**注意**：submodule 被 `git submodule update` 或切换主仓库分支后很容易落到 detached HEAD，直接提交会造出游离提交，push 时需要额外指定引用。

### 1.2 ElaWidgetTools 的三处 Qt 6.7 适配

`CMakeLists.txt` 里有三段刻意为之的代码，删掉任何一段都会编译失败。改动前先读注释。

| 位置 | 作用 | 为什么必须有 |
|---|---|---|
| 只 `add_subdirectory(third_party/ElaWidgetTools/ElaWidgetTools)` | 跳过上游顶层的 `CMakeLists.txt` | 顶层有 `QT_VERSION > 6.7.0` 的 `FATAL_ERROR`，会直接拒绝本项目使用的 Qt 6.7.1；同时避免其硬编码的 `QT_SDK_DIR` |
| 自建 `Qt6::WidgetsPrivate` INTERFACE 目标 | 补齐上游 `ElaWidgetTools/CMakeLists.txt:55` 的硬依赖 | Qt 的 Windows 安装没有导出 `Qt6WidgetsPrivate` 的 CMake 包，但私有头文件本身是齐的 |
| `/FIcpp_style.hpp` 与 `/FIela_qt67_force_include.h` | 强制预包含两个头 | 前者提供 `elif` 宏；后者补齐上游 9 个 private 头缺失的 `QPoint` / `QIODevice` 等 include（Qt 6.7 的头文件传递关系变了） |

### 1.3 静态 Qt 下 ElaWidgetTools 必须是 STATIC

```cmake
if(EXISTS "${QT6_INSTALL_PREFIX}/bin/Qt6Core.dll")
    # 动态 Qt
else()
    # 静态 Qt：强制 ELAWIDGETTOOLS_BUILD_STATIC_LIB=ON
endif()
```

如果静态 Qt 还把 ElaWidgetTools 编成 DLL，Qt 会同时被静态链接进 DLL 与 exe，进程里存在两份 Qt 实例，元对象系统、单例、跨模块信号槽全部失效。

**注意判定方式**：不能用 `QT_STATIC` 宏判断 —— 静态 Qt 的 `QT_STATIC` 定义在 `include/QtCore/qconfig.h` 里，不通过 CMake 的 `INTERFACE_COMPILE_DEFINITIONS` 传递，命令行上看不到 `-DQT_STATIC`。

### 1.4 构建类型只能是 Release / RelWithDebInfo

`D:\Qt\6.7.1-static` 只提供 Release 库，没有 `Qt6Widgetsd.lib`。用 `Debug` 会直接找不到库。

---

## 二、ElaWindow 的用法陷阱

### 2.1 必须用 `addPageNode()`，不能用 `addCentralWidget()`

`ElaWindow` 的堆栈有两层：

```
外层 _centerStackedWidget
└── 第 0 页 navigationCentralWidget（固定）
    └── 内层 _navigationCenterStackedWidget  ← 导航页在这里
```

- `addCentralWidget()` 只把页面追加到**外层第 1 页**，既不切页，也不在内层堆栈里 → 界面一片空白
- `addPageNode()` 才会加到内层堆栈并自动切过去

### 2.2 侧边导航栏已禁用，原因如下

```cpp
setIsNavigationBarEnable(false);
```

因为 `ElaNavigationBar::addPageNode()` 要求 page 非空（`if (!page) return PageInvalid;`），且点击必定切换中央堆栈（`ElaWindowPrivate::onNavigationNodeClicked` 拿到 page 就 `doWindowStackSwitch`）。本项目需要「点击菜单直接执行动作、不切页」，所以只能关掉它。

只有 `addFooterNode()` 接受 `page == nullptr`，但它固定在导航栏底部。

### 2.3 标题栏按钮要手动关

`ElaAppBar` 默认开启 `RouteBackButtonHint | RouteForwardButtonHint`，而 `ElaWindow` 构造时还会额外加 `NavigationButtonHint`。这三颗按钮都只对内建导航栏/路由栈有意义，本项目全部关掉：

```cpp
setWindowButtonFlag(ElaAppBarType::NavigationButtonHint, false);
setWindowButtonFlag(ElaAppBarType::RouteBackButtonHint, false);
setWindowButtonFlag(ElaAppBarType::RouteForwardButtonHint, false);
```

### 2.4 已知脆弱点：ElaTabBar

`ElaTabBar.cpp` 里有 `static_cast<QTabBarPrivate*>(QTabBar::d_ptr.data())`，直接依赖 Qt 私有类的内部布局。当前 Qt 6.7.1 下正常，但**任何 Qt 小版本升级都必须重新验证标签栏行为**。

---

## 三、UI 组件的使用约定

### 3.1 不要直接用 Qt 原生对话框

Ela 没有 `QInputDialog` / `QMessageBox` 的等价物。一律用 `src/ui/` 下的封装：

| 需求 | 用这个 |
|---|---|
| 单行文本输入 | `InputDialog::getText()` |
| 单选下拉 | `SelectDialog::getItem()` |
| 翻译/音译语言双选 | `LangSelectDialog` |
| 逐行可复制的只读结果 | `CopyableRowsDialog::show()` |
| 需要用户二选一确认 | `MainWindow::askConfirm()`（内部是 `ElaContentDialog`） |
| 时间码格式选项 | `TimeFormatDialog` |

### 3.2 编辑器要用 `TtmlEditor`

`src/ui/ttml_editor.h` 继承 `ElaPlainTextEdit`，只接受拖入的 `.ttml` 文件，并通过 `ttmlFileDropped` 信号交给 `MainWindow` 处理（不自己读文件，保证走统一的 `setEditorText()`）。

### 3.3 容器需要显式背景

`ElaPlainTextEdit` 构造里写死了 `background-color:transparent`，`ElaTreeView` 同样。它们必须放在有底色的容器里，否则看起来是「空的」。`MainWindow` 里的 `content` 容器就是这么做的，并订阅了 `ElaTheme::themeModeChanged` 跟随主题。

---

## 四、业务逻辑的关键语义

### 4.1 `parse()` 的缓存与失效

```cpp
bool parse() { if (_lyric) return true; /* ... fromTTML ... */ }   // 有缓存直接返回
void onEditorTextChanged() { /* ... */ _lyric.reset(); }           // 文本一变就清
```

`onEditorTextChanged` 里的 `_lyric.reset()` **不能删**。删了之后导出/复制会一直用第一次解析的结果，而且完全不报错。

### 4.2 复制路径传空参数是刻意的

源项目除 LRC 外，复制各格式都是传空参数、只取第一段（`toLYS("").first`、`std::get<0>(toQRC("",""))`）。空语言查不到翻译/音译，返回的对应段为空 —— 这是「只复制正文」的实现方式，不是 bug。

真正的语言选择在**导出**路径里（`LangSelectDialog`）。

### 4.3 `QFileInfo::baseName()` 会截断带点的文件名

```cpp
// 错：「一颗方糖悬滞的时间 (feat. 阿兰·达瓦卓玛).qrc」→「一颗方糖悬滞的时间 (feat」
fileInfo.baseName()
// 对：去掉最后一个扩展名
fileInfo.completeBaseName()
```

所有需要从主文件名派生副文件名的地方（QRC / LYS / YRC 的副文件）都必须用 `completeBaseName()`。

---

## 五、代码风格

### 5.1 逻辑运算用关键字

| 用 | 不用 |
|---|---|
| `and` | `&&`（注意：右值引用 `T&&` 不能改） |
| `or` | `\|\|` |
| `not` | `!` |
| `elif` | `else if` |

`and` / `or` / `not` 是 C++ 原生替代记号（关键字），无需宏；`elif` 由 `src/common/cpp_style.hpp` 提供，靠 `/FI` 注入。

**副作用**：`elif` 只对主 target 的编译单元有效。如果把某个用了 `elif` 的文件挪进别的 target，编译会失败，而报错指向一行看起来完全正常的 `elif`。

### 5.2 格式化

规则来自仓库根的 `.clang-format`（行尾固定 LF，大括号在行尾），用 clang-format 直接跑：

```powershell
# 单个文件
clang-format -i --style=file src\utils\misc.cpp

# 整个源码目录（排除 third_party 子模块）
Get-ChildItem src -Recurse -File | Where-Object { $_.Extension -in '.cpp','.h' } |
    ForEach-Object { clang-format -i --style=file $_.FullName }

# 只检查不改（非零退出码表示有文件不合规）
clang-format --dry-run --Werror --style=file src\utils\misc.cpp
```

`.gitattributes` 里的 `* text=auto eol=lf` 是第二层保险。

**不要用 CLion 的 `Ctrl+Alt+L`** —— 它读的是 IDE 自己的 Code Style（K&R 但星号贴变量名、命名空间缩进），与 `.clang-format` 不一致，会产生大量无关 diff。要用就在 CLion 里勾上 `Settings → Editor → Code Style → Enable ClangFormat`。

---

## 六、私有实现

歌词编解码（KRC）的**实现**不随仓库分发：

| 项 | 内容 |
|---|---|
| 公开接口 | `src/utils/krc_codec.h`（纯 C，不含任何 Qt 类型） |
| C++ 便利包装 | `src/utils/krc_codec_cpp.hpp`（inline，无额外编译单元） |
| 仓库里的空槽位 | `src/utils/krc_codec_stub.cpp` |
| 技术本质 | 二进制：`krc1` 头 + XOR 加密的 zlib 流 |
| 主要依赖 | `qCompress` / `qUncompress` / `<QtEndian>` |

CMake 用 `fttml_pick_codec(krc)` 做二选一，**调用方不需要任何条件编译**。
空槽位构建下菜单项照常可见，点击时提示「此构建未包含 KRC 实现」。

改动函数签名时必须同步更新头文件与空槽位（若本地持有实现也需同步）。

**风险**：本地私有实现目录已加入 `.gitignore`，因此在主仓库执行 `git clean -xfd` 会把它删掉。操作前确认已另存并提交到私有上游。

---

## 七、菜单结构与源项目的关系

菜单树严格对应 `F:\Qt\ttml-tool\src\dialogs\MainWindow.ui` 的解析结果，不自行重组。如果需要核对，用这个脚本解析 `.ui`：

```powershell
F:\SDK\Python313\python.exe F:\DS\python\temp\parse_ui_menu.py F:\Qt\ttml-tool\src\dialogs\MainWindow.ui
```

已知的三处**刻意偏离**源项目：

1. 「元数据」菜单里预设/其它/作词原本收在「复制」二级菜单下，本项目提到一级并加了「复制」前缀，用分割线与查询项分开
2. 「歌词编解码」菜单是新增的，源项目对应位置是未实现的「KRC处理」
3. 「小工具」菜单按「是否修改编辑器内容」拆成两区，中间加分割线：
   - 不修改内容：生成文件名、复制生成命令、复制生成命令(Git)，结果只写剪贴板
   - 会修改内容：格式化时间戳、翻译/音译转逐行、移除标注，直接改写编辑器里的 TTML

   源项目是平铺的六项。新增带副作用的菜单项时，应该放在分割线下方。

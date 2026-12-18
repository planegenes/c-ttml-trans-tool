#include "mainwindow.h"

#include "ElaContentDialog.h"
#include "ElaContentDialog.h"
#include "ElaMenu.h"
#include "ElaMenuBar.h"
#include "ElaPlainTextEdit.h"
#include "ElaPushButton.h"
#include "ElaSpinBox.h"
#include "ElaStatusBar.h"
#include "ElaText.h"
#include "ElaTheme.h"

#include "src/config/app_config.h"
#include "src/ui/copyable_rows_dialog.h"
#include "src/ui/input_dialog.h"
#include "src/ui/lang_select_dialog.h"
#include "src/ui/select_dialog.h"
#include "src/ui/time_format_dialog.h"
#include "src/ui/ttml_editor.h"
#include "src/utils/krc_codec_cpp.hpp"
#include "src/utils/http_client.h"
#include "src/utils/misc.h"
#include "src/utils/opencc_converter.h"
#include "src/utils/qq_music.h"
#include "src/utils/ttml_offset.h"

// lyric 库（LyricParser），include 目录已由它的 target 导出
#include "LyricObject.hpp"
#include "utils.hpp"

#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QDebug>
#include <QDomDocument>
#include <QEventLoop>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFontDatabase>
#include <QHBoxLayout>
#include <QLocalServer>
#include <QLocalSocket>
#include <QRegularExpression>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QScrollBar> // _editor->verticalScrollBar() 返回 QScrollBar*，qabstractscrollarea.h 只前向声明
#include <QTextOption>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>
#include <QWidget>

#include <cstdint>
#include <list>
#include <tuple>
#include <utility>

namespace {
// 源项目 MainWindow.cpp 顶部的 preset_metas 常量表
const QList<std::pair<QString, QString>> kPresetMetaNames{
    {"musicName", "音乐名称"},
    {"artists", "音乐作者"},
    {"album", "音乐专辑名称"},
    {"ncmMusicId", "歌曲关联网易云音乐 ID"},
    {"qqMusicId", "歌曲关联 QQ 音乐 ID"},
    {"spotifyId", "歌曲关联 Spotify 音乐 ID"},
    {"appleMusicId", "歌曲关联 Apple Music 音乐 ID"},
    {"isrc", "歌曲关联 ISRC"},
};

// 递归把 XML 里所有文本节点交给 OpenCC 转换。
// 与源项目 node_t2s / node_s2t 等价，两份代码只差一个转换器所以合并成一个。
void transformTextNodes(QDomNode& node, const tool::utils::OpenCCConverter& converter) {
    if (node.isNull()) {
        return;
    }

    if (node.isElement()) {
        const auto element = node.toElement();

        // <head> 是元数据（歌名、作者、ID），不参与繁简转换
        if (element.tagName() == QStringLiteral("head")) {
            return;
        }

        // 翻译行不转，否则会与原文一起被改掉
        if (element.tagName() == QStringLiteral("span") and
            element.attribute(QStringLiteral("ttm:role")) == QStringLiteral("x-translation")) {
            return;
        }
    }

    if (node.isText()) {
        const auto content = node.nodeValue();
        if (not content.trimmed().isEmpty()) {
            node.setNodeValue(converter.convert(content));
        }
    }

    // 先存下 nextSibling：递归过程中 setNodeValue 可能影响兄弟关系
    auto child = node.firstChild();
    while (not child.isNull()) {
        const auto next = child.nextSibling();
        transformTextNodes(child, converter);
        child = next;
    }
}

// compressTtml 只返回枚举，直接在状态栏给出可读原因
QString compressStatusText(lyric::utils::Status status) {
    switch (status) {
        case lyric::utils::Status::InvalidFormat:
            return QStringLiteral("压缩失败：无法解析为 XML");
        case lyric::utils::Status::InvalidStructure:
            return QStringLiteral("压缩失败：TTML 结构错误");
        case lyric::utils::Status::InvalidTimeFormat:
            return QStringLiteral("压缩失败：时间戳格式错误");
        case lyric::utils::Status::Success:
            break;
    }
    return QStringLiteral("压缩失败");
}

// 其他格式解析失败时的可读原因
QString importStatusText(const LyricObject::Status status) {
    switch (status) {
        case LyricObject::Status::InvalidFormat:
            return QStringLiteral("无法解析格式");
        case LyricObject::Status::InvalidStructure:
            return QStringLiteral("结构错误");
        case LyricObject::Status::InvalidTimeFormat:
            return QStringLiteral("时间戳格式错误");
        case LyricObject::Status::Success:
            break;
    }
    return QStringLiteral("未知错误");
}

// 读 UTF-8 文本文件（不存在或打不开返回空串）
QString readUtf8File(const QString& path) {
    QFile file(path);
    if (not file.open(QIODevice::ReadOnly)) {
        return {};
    }
    return QString::fromUtf8(file.readAll());
}

// 替换编辑器文本并尽量保持垂直滚动位置（按比例），避免 setPlainText 后跳回顶部
void setEditorPlainTextKeepScroll(TtmlEditor* editor, const QString& text) {
    auto* scrollBar = editor->verticalScrollBar();
    const bool canRestore = scrollBar and scrollBar->isVisible() and scrollBar->maximum() > 0;
    const double ratio = canRestore ? static_cast<double>(scrollBar->value()) / scrollBar->maximum() : 0.0;
    editor->setPlainText(text);
    if (canRestore) {
        scrollBar->setValue(static_cast<int>(ratio * scrollBar->maximum()));
    }
}
} // namespace

MainWindow::MainWindow(QWidget* parent) : ElaWindow(parent) {
    setWindowTitle(QStringLiteral("F-TTML-Tool"));
    resize(1280, 820);
    // 8 个菜单 + 标题 + 窗口按钮的最小可用宽度。低于此值时菜单栏会被截断。
    setMinimumSize(1120, 640);

    // 关闭 Ela 自带的侧边导航栏（它的 page 节点必然切页，本项目用菜单栏做入口）
    setIsNavigationBarEnable(false);
    // 标题栏按钮：本项目不做页面路由，导航/前进/返回 三个按钮都没用。
    // ElaAppBar 的默认 flags 里包含 RouteBack/RouteForward，一并关掉。
    setWindowButtonFlag(ElaAppBarType::NavigationButtonHint, false);
    setWindowButtonFlag(ElaAppBarType::RouteBackButtonHint, false);
    setWindowButtonFlag(ElaAppBarType::RouteForwardButtonHint, false);

    initMenuBar();
    initStatusBar();

    // 按 settings.ini 里的配置应用网络代理（作用于导入链接、QQ 音乐查询等）
    tool::utils::applyProxyFromConfig();

    // 繁简转换器：构造时创建 OpenCC 实例，失败时 isValid() 为 false（convert 会原样返回）
    _t2sConverter = std::make_unique<tool::utils::OpenCCConverter>(BuiltinConfig::T2s);
    _s2tConverter = std::make_unique<tool::utils::OpenCCConverter>(BuiltinConfig::S2t);

    // Ela 的内置第 0 页是 navigationCentralWidget（内含导航栏 + 中央堆栈），
    // addCentralWidget 会把新页追加为第 1 页，不主动切过去就永远看不到。
    auto* central = new QWidget(this);
    auto* layout = new QVBoxLayout(central);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    // ElaPlainTextEdit 自带 transparent 背景，必须有容器提供底色，
    // 否则整块工作区看起来是“空的”。
    auto* content = new QWidget(central);
    content->setObjectName(QStringLiteral("fttmlContent"));
    content->setAttribute(Qt::WA_StyledBackground, true);

    auto* contentLayout = new QVBoxLayout(content);
    contentLayout->setContentsMargins(16, 12, 16, 12);
    contentLayout->setSpacing(10);
    contentLayout->addWidget(createToolBar(content));
    initEditor(content);
    contentLayout->addWidget(_editor, 1);

    layout->addWidget(content);

    // 背景色跟随主题变化
    const auto applyBackground = [content](ElaThemeType::ThemeMode mode) {
        content->setStyleSheet(
            QStringLiteral("#fttmlContent{background-color:%1;}").arg(ElaThemeColor(mode, WindowBase).name()));
    };
    applyBackground(eTheme->getThemeMode());
    connect(eTheme, &ElaTheme::themeModeChanged, content, applyBackground);

    //  注意：必须用 addPageNode，不能用 addCentralWidget。
    //   addCentralWidget 会把页面追加到外层容器堆栈（第 0 页是 Ela 内置的
    //   navigationCentralWidget），既不自动切页，也不在导航栏容器的内层堆栈里；
    //   addPageNode 才会把页面加到 navigationCentralWidget 内部的中央堆栈并切过去。
    addPageNode(QStringLiteral("编辑器"), central);

    // 管道服务端必须在 _editor 就绪之后启动
    initIpcServer();
}

// ---------------------------------------------------------------------------
// 命名管道服务端
//   「小工具 → 复制生成命令」生成的 PowerShell 会从这条管道读取编辑器内容：
//     $c = New-Object System.IO.Pipes.NamedPipeClientStream('.', 'C_TTML_TOOL', ...)
//     $c.Connect(2000) ; $r = New-Object System.IO.StreamReader($c) ; $d = $r.ReadToEnd()
//   没有服务端监听的话，那条命令会 Connect 超时失败。
// ---------------------------------------------------------------------------
void MainWindow::initIpcServer() {
    auto* server = new QLocalServer(this);

    // 上次异常退出可能留下同名管道，先清掉；Qt 自己在析构时也会移除
    QLocalServer::removeServer(tool::utils::dbPipeName());

    connect(server, &QLocalServer::newConnection, this, [this, server]() {
        auto* client = server->nextPendingConnection();
        if (client == nullptr) {
            return;
        }

        // 与源项目一致：一次性把当前编辑器内容写过去，然后主动断开，防止阻塞
        client->write(_editor->toPlainText().toUtf8());
        client->flush();
        client->disconnectFromServer();
    });

    if (not server->listen(tool::utils::dbPipeName())) {
        // 监听失败不影响其它功能，只是「复制生成命令」跑不通
        qWarning() << "[ipc] 管道监听失败：" << server->errorString();
        if (_statusBar != nullptr) {
            _statusBar->showMessage(QStringLiteral("命名管道监听失败，生成命令将无法工作"), 5000);
        }
    }
}

MainWindow::~MainWindow() = default;

// ---------------------------------------------------------------------------
// 菜单栏：按 ttml-tool 的 MainWindow.ui 菜单树平移
// ---------------------------------------------------------------------------
void MainWindow::initMenuBar() {
    // 菜单树严格按 ttml-tool 的 MainWindow.ui 解析结果平移，不自行重组：
    //
    //   [导入]      [从其它文件] LYS/QRC/YRC/KRC · 从 TTML 文件 · 从剪贴板 · 从网络链接
    //   [导出]      TTML/AMLL/ASS/LRC/SPL/LYS/QRC/YRC/KRC/TXT
    //   [复制]      同上 10 种
    //   [繁简转换]  简转繁(actions2t) · 繁转简(actiont2s)
    //   [KRC处理]   编码 · 解码
    //   [元数据]    [复制] 预设 · 其它 · 作词   |   查询另一 Qmid
    //   [小工具]    生成文件名 · 格式化时间戳 · 复制生成命令 · 复制生成命令(Git) · 翻译/音译转逐行 · 移除标注
    //   [配置]      Github ID
    //
    // 注：.ui 里还有 actiontoShort / actiontoLong / preview 三个 action，
    // 但它们没有被任何菜单 addaction 引用（孤儿 action），所以不显示。
    auto* menuBar = new ElaMenuBar(this);

    // 导入
    auto* menuInput = new ElaMenu(QStringLiteral("导入"), this);
    auto* menuFromOther = new ElaMenu(QStringLiteral("从其它文件"), this);
    // 源项目里 on_fromLYS/QRC/YRC 三个槽的函数体是空的，fromKRC 甚至没有绑定槽；
    // 这里按导出的逆向逻辑补上实现（解析成 LyricObject 再转成 TTML 进编辑器）。
    addHandledAction(menuFromOther, QStringLiteral("LYS"), &MainWindow::onImportFromLYS);
    addHandledAction(menuFromOther, QStringLiteral("QRC"), &MainWindow::onImportFromQRC);
    addHandledAction(menuFromOther, QStringLiteral("YRC"), &MainWindow::onImportFromYRC);
    addHandledAction(menuFromOther, QStringLiteral("KRC"), &MainWindow::onImportFromKRC);
    menuInput->addMenu(menuFromOther);
    addHandledAction(menuInput, QStringLiteral("从 TTML 文件"), &MainWindow::onImportFromFile);
    addHandledAction(menuInput, QStringLiteral("从剪贴板"), &MainWindow::onImportFromClipboard);
    addHandledAction(menuInput, QStringLiteral("从网络链接"), &MainWindow::onImportFromUrl);
    menuBar->addMenu(menuInput);

    // 导出：10 种格式全部实现
    auto* menuOutput = new ElaMenu(QStringLiteral("导出"), this);
    addHandledAction(menuOutput, QStringLiteral("TTML"), &MainWindow::onExportTTML);
    addHandledAction(menuOutput, QStringLiteral("AMLL"), &MainWindow::onExportAMLL);
    addHandledAction(menuOutput, QStringLiteral("ASS"), &MainWindow::onExportASS);
    addHandledAction(menuOutput, QStringLiteral("LRC"), &MainWindow::onExportLRC);
    addHandledAction(menuOutput, QStringLiteral("SPL"), &MainWindow::onExportSPL);
    addHandledAction(menuOutput, QStringLiteral("LYS"), &MainWindow::onExportLYS);
    addHandledAction(menuOutput, QStringLiteral("QRC"), &MainWindow::onExportQRC);
    addHandledAction(menuOutput, QStringLiteral("YRC"), &MainWindow::onExportYRC);
    addHandledAction(menuOutput, QStringLiteral("KRC"), &MainWindow::onExportKRC);
    addHandledAction(menuOutput, QStringLiteral("TXT"), &MainWindow::onExportTXT);
    menuBar->addMenu(menuOutput);

    // 复制：全部 10 种格式
    // LRC 选择额外信息，KRC 选择内嵌翻译/音译语言；
    // LYS/YRC 传空参数取 .first，QRC 传空参数取 std::get<0>，只复制正文。
    auto* menuCopy = new ElaMenu(QStringLiteral("复制"), this);
    addHandledAction(menuCopy, QStringLiteral("TTML"), &MainWindow::onCopyAsTTML);
    addHandledAction(menuCopy, QStringLiteral("AMLL"), &MainWindow::onCopyAsAMLL);
    addHandledAction(menuCopy, QStringLiteral("ASS"), &MainWindow::onCopyAsASS);
    addHandledAction(menuCopy, QStringLiteral("LRC"), &MainWindow::onCopyAsLRC);
    addHandledAction(menuCopy, QStringLiteral("SPL"), &MainWindow::onCopyAsSPL);
    addHandledAction(menuCopy, QStringLiteral("LYS"), &MainWindow::onCopyAsLYS);
    addHandledAction(menuCopy, QStringLiteral("QRC"), &MainWindow::onCopyAsQRC);
    addHandledAction(menuCopy, QStringLiteral("YRC"), &MainWindow::onCopyAsYRC);
    addHandledAction(menuCopy, QStringLiteral("KRC"), &MainWindow::onCopyAsKRC);
    addHandledAction(menuCopy, QStringLiteral("TXT"), &MainWindow::onCopyAsTXT);
    menuBar->addMenu(menuCopy);

    // 繁简转换
    // 注意命名与文本的方向：actions2t = simplified to traditional = 「简转繁」
    //                     actiont2s = traditional to simplified = 「繁转简」
    auto* menuConvert = new ElaMenu(QStringLiteral("繁简转换"), this);
    addHandledAction(menuConvert, QStringLiteral("简转繁"), &MainWindow::onToTraditional);
    addHandledAction(menuConvert, QStringLiteral("繁转简"), &MainWindow::onToSimplified);
    menuBar->addMenu(menuConvert);

    // 歌词编解码：KRC（加密二进制）
    auto* menuCodec = new ElaMenu(QStringLiteral("歌词编解码"), this);
    addHandledAction(menuCodec, QStringLiteral("KRC 解码"), &MainWindow::onDecodeKrc);
    addHandledAction(menuCodec, QStringLiteral("KRC 编码"), &MainWindow::onEncodeKrc);
    menuBar->addMenu(menuCodec);

    // 元数据
    // 源项目把预设/其它/作词 收在「复制」二级菜单下；这里提到一级并加上“复制”前缀，
    // 再用分割线与下面的查询项分开（上：复制类操作，下：查询类操作）。
    auto* menuMeta = new ElaMenu(QStringLiteral("元数据"), this);
    addHandledAction(menuMeta, QStringLiteral("复制预设"), &MainWindow::onCopyPresetMeta);
    addHandledAction(menuMeta, QStringLiteral("复制其它"), &MainWindow::onCopyExtraMeta);
    addHandledAction(menuMeta, QStringLiteral("复制作词"), &MainWindow::onCopySongWriter);
    menuMeta->addSeparator();
    addHandledAction(menuMeta, QStringLiteral("查询另一 Qmid"), &MainWindow::onQueryAnotherQid);
    addHandledAction(menuMeta, QStringLiteral("从分享链接查询"), &MainWindow::onResolveShareLink);
    menuBar->addMenu(menuMeta);

    // 小工具
    // 按「是否修改编辑器内容」分两区，中间用分割线隔开：
    // 上半区只读（结果写剪贴板）；下半区会改写编辑器里的 TTML，有副作用。
    auto* menuTools = new ElaMenu(QStringLiteral("小工具"), this);

    // —— 不修改内容 ——
    // 源 .ui 里 getFilename 的 text 是「生成文件名」，toolTip 才是「生成符合 db 要求的文件名」
    auto* generateFilenameAction =
        addHandledAction(menuTools, QStringLiteral("生成文件名"), &MainWindow::onGenerateFilename);
    generateFilenameAction->setToolTip(QStringLiteral("生成符合 db 要求的文件名"));
    auto* dbCommandAction = addHandledAction(menuTools, QStringLiteral("复制生成命令"), &MainWindow::onCopyDbCommand);
    dbCommandAction->setToolTip(QStringLiteral("复制 powershell 命令用于写入到 db 对应文件中"));
    addHandledAction(menuTools, QStringLiteral("复制生成命令(Git)"), &MainWindow::onCopyGitCommitCommand);

    menuTools->addSeparator();

    // —— 会修改编辑器内容 ——
    addHandledAction(menuTools, QStringLiteral("格式化时间戳"), &MainWindow::onFormatTime);
    addHandledAction(menuTools, QStringLiteral("翻译/音译转逐行"), &MainWindow::onToLineTrans);
    addHandledAction(menuTools, QStringLiteral("移除标注"), &MainWindow::onRemoveRuby);

    menuBar->addMenu(menuTools);

    // 配置：Github ID 与网络代理
    auto* menuConfig = new ElaMenu(QStringLiteral("配置"), this);
    addHandledAction(menuConfig, QStringLiteral("Github ID"), &MainWindow::onConfigGithubId);
    menuConfig->addSeparator();
    addHandledAction(menuConfig, QStringLiteral("代理方式"), &MainWindow::onConfigProxyMode);
    addHandledAction(menuConfig, QStringLiteral("代理链接"), &MainWindow::onConfigProxyUrl);
    menuBar->addMenu(menuConfig);

    setMenuBar(menuBar);
}

// ---------------------------------------------------------------------------
// 顶部工具条：偏移 / 压缩 / 复制 / 字数
// ---------------------------------------------------------------------------
QWidget* MainWindow::createToolBar(QWidget* container) {
    auto* row = new QWidget(container);

    auto* layout = new QHBoxLayout(row);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(8);

    _offsetButton = new ElaPushButton(QStringLiteral("偏移"), row);
    _offsetSpin = new ElaSpinBox(row);
    // 源项目：ui->offsetCount->setMinimum(INT32_MIN); setMaximum(INT32_MAX);
    _offsetSpin->setRange(INT32_MIN, INT32_MAX);
    _offsetSpin->setSuffix(QStringLiteral(" ms"));

    _compressButton = new ElaPushButton(QStringLiteral("压缩"), row);

    _copyButton = new ElaPushButton(QStringLiteral("复制"), row);
    _countLabel = new ElaText(QStringLiteral("0"), 14, row);

    layout->addWidget(_offsetButton);
    layout->addWidget(_offsetSpin);
    layout->addSpacing(16);
    layout->addWidget(_compressButton);
    layout->addSpacing(16);
    layout->addWidget(_copyButton);
    layout->addStretch();
    layout->addWidget(_countLabel);

    connect(_offsetButton, &ElaPushButton::clicked, this, &MainWindow::onApplyOffset);
    connect(_compressButton, &ElaPushButton::clicked, this, &MainWindow::onCompressTtml);
    connect(_copyButton, &ElaPushButton::clicked, this, &MainWindow::onCopyEditorText);

    return row;
}

void MainWindow::initEditor(QWidget* container) {
    // TtmlEditor 只是在 ElaPlainTextEdit 上重写了 dragEnterEvent / dropEvent，
    // 用于支持把 .ttml 文件拖进来。
    _editor = new TtmlEditor(container);
    _editor->setPlaceholderText(QStringLiteral("粘贴文本或拖动文件到此处"));

    // ---- 以下四项均平移自 ttml-tool 的 MainWindow.cpp / MainWindow.ui ----
    // 1) 任意位置换行（源：ui->TTMLTextEdit->setWordWrapMode(QTextOption::WrapAnywhere)）
    _editor->setWordWrapMode(QTextOption::WrapAnywhere);

    // 2) 横向滚动条常关，纵向按需（源：.ui 里的两个 ScrollBarPolicy 属性）
    _editor->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    _editor->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);

    // 3) 等宽字体 Sarasa，14 磅（源：addApplicationFont("://asset/Sarasa.ttf") + setPointSize(14)）
    if (const int fontId = QFontDatabase::addApplicationFont(QStringLiteral(":/fonts/Sarasa.ttf")); fontId != -1) {
        const auto families = QFontDatabase::applicationFontFamilies(fontId);
        if (not families.isEmpty()) {
            QFont monoFont(families.at(0));
            monoFont.setPointSize(14);
            _editor->setFont(monoFont);
        } else {
            qWarning() << "[font] Sarasa.ttf 加载成功但未解析出字族名";
        }
    } else {
        qWarning() << "[font] Sarasa.ttf 加载失败，回退到系统默认字体";
    }

    // 4) 对应源项目的 on_TTMLTextEdit_textChanged：
    //    源里会 _lyric.reset() 清解析缓存、更新字数、从 TTML 元数据提取标题。
    //    放弃 .ui 后 connectSlotsByName 失效，这里必须显式连接。
    connect(_editor, &QPlainTextEdit::textChanged, this, &MainWindow::onEditorTextChanged);

    // 5) 拖入 .ttml 文件（源项目 MPlainTextEdit 的 dragEnterEvent / dropEvent）
    connect(_editor, &TtmlEditor::ttmlFileDropped, this, &MainWindow::onTtmlFileDropped);
}

void MainWindow::initStatusBar() {
    _statusBar = new ElaStatusBar(this);
    setStatusBar(_statusBar);
    _statusBar->showMessage(QStringLiteral("就绪"));
}

// ---------------------------------------------------------------------------
// 占位动作
// ---------------------------------------------------------------------------
QAction* MainWindow::addStub(ElaMenu* menu, const QString& text, const QString& key) {
    auto* action = menu->addAction(text);
    connect(action, &QAction::triggered, this, [this, key]() { onPlaceholder(key); });
    return action;
}

QAction* MainWindow::addHandledAction(ElaMenu* menu, const QString& text, void (MainWindow::*slot)()) {
    auto* action = menu->addAction(text);
    connect(action, &QAction::triggered, this, slot);
    return action;
}

// ---------------------------------------------------------------------------
// 配置：settings.ini 的 github_id
//   源项目：on_configGithubId_triggered()，用 QInputDialog::getText 输入，
//   存到 _config（QSettings），并在 getFilename / parseCommand / parseGitCommit
//   三个小工具里消费。这三个小工具不依赖 lyric，所以本阶段已完整迁移。
// ---------------------------------------------------------------------------
bool MainWindow::ensureGithubId() {
    auto& config = AppConfig::instance();
    if (config.hasGithubId()) {
        return true;
    }

    // 与源项目一致：未配置时先弹出设置框，取消则中止后续动作
    onConfigGithubId();
    return config.hasGithubId();
}

void MainWindow::onConfigProxyMode() {
    auto& config = AppConfig::instance();

    const QStringList options{QStringLiteral("不使用"), QStringLiteral("跟随系统"), QStringLiteral("手动")};
    const QString current = config.proxyMode();
    int current_index = 1;
    if (current == QLatin1String("none")) current_index = 0;
    elif (current == QLatin1String("manual")) current_index = 2;

    const auto selected = SelectDialog::getItem(
        this, QStringLiteral("代理方式"), QStringLiteral("请选择网络代理方式："), options, current_index);
    if (not selected.has_value()) {
        return;
    }

    QString mode = QStringLiteral("system");
    if (selected.value() == options.at(0)) mode = QStringLiteral("none");
    elif (selected.value() == options.at(2)) mode = QStringLiteral("manual");

    config.setProxyMode(mode);
    tool::utils::applyProxyFromConfig();
    _statusBar->showMessage(QStringLiteral("代理方式已设为 %1").arg(selected.value()), 4000);
}

void MainWindow::onConfigProxyUrl() {
    auto& config = AppConfig::instance();

    InputDialog dialog(QStringLiteral("代理链接"),
                       QStringLiteral("请输入代理地址（http:// 或 socks5://，留空清除）："),
                       config.proxyUrl(), this);
    if (dialog.exec() != QDialog::Accepted) {
        return;
    }
    const auto url = dialog.text().trimmed();
    if (not url.isEmpty()) {
        const QUrl parsed(url);
        const auto scheme = parsed.scheme().toLower();
        if (not parsed.isValid() or parsed.host().isEmpty() or parsed.port(1) <= 0 or
            (scheme != QStringLiteral("http") and scheme != QStringLiteral("socks5") and
             scheme != QStringLiteral("socks5h"))) {
            _statusBar->showMessage(QStringLiteral("代理地址无效，请使用 http://主机:端口 或 socks5://主机:端口"), 5000);
            return;
        }
    }

    config.setProxyUrl(url);
    tool::utils::applyProxyFromConfig();
    _statusBar->showMessage(url.isEmpty() ? QStringLiteral("已清空代理地址")
                                          : QStringLiteral("代理地址已保存到 %1").arg(config.filePath()),
                            5000);
}

void MainWindow::onConfigGithubId() {
    auto& config = AppConfig::instance();

    const auto id = InputDialog::getText(
        this, QStringLiteral("Github ID"), QStringLiteral("请输入 Github ID："), config.githubId());
    if (id.isEmpty()) {
        _statusBar->showMessage(QStringLiteral("Github ID 不能为空，已取消"), 4000);
        return;
    }

    config.setGithubId(id);
    qInfo().noquote() << "[config] github_id =" << id << "->" << config.filePath();
    _statusBar->showMessage(QStringLiteral("Github ID 已保存到 %1").arg(config.filePath()), 5000);
}

QString MainWindow::makeDbRelativePath() const {
    // 源项目格式：raw-lyrics/<毫秒时间戳>-<github_id>-<8 位随机>.ttml
    return QStringLiteral("raw-lyrics/%1-%2-%3.ttml")
        .arg(tool::utils::timestampMillis())
        .arg(AppConfig::instance().githubId())
        .arg(QString::fromStdString(tool::utils::generateUniqueId(8)));
}

void MainWindow::onGenerateFilename() {
    if (not ensureGithubId()) {
        return;
    }

    const auto path = makeDbRelativePath();
    QApplication::clipboard()->setText(path);
    _statusBar->showMessage(QStringLiteral("已复制文件名：%1").arg(path), 5000);
}

void MainWindow::onCopyDbCommand() {
    if (not ensureGithubId()) {
        return;
    }

    const auto filePath = makeDbRelativePath();
    const auto windowsPath = QString(filePath).replace(QLatin1Char('/'), QLatin1Char('\\'));

    const auto command =
        QStringLiteral(
            "$c=New-Object System.IO.Pipes.NamedPipeClientStream('.', '%1', [System.IO.Pipes.PipeDirection]::In); "
            "$c.Connect(2000); "
            "$r=New-Object System.IO.StreamReader($c); "
            "$d=$r.ReadToEnd().Trim(); "
            "$r.Close(); $c.Close(); "
            "if($d){ $d | Set-Content -Path '%2' -Encoding UTF8 -NoNewline }")
            .arg(tool::utils::dbPipeName(), windowsPath);

    QApplication::clipboard()->setText(command);
    _statusBar->showMessage(QStringLiteral("已复制 powershell 命令"), 5000);
}

void MainWindow::onCopyGitCommitCommand() {
    if (not ensureGithubId()) {
        return;
    }

    // 源项目在这里又调了一次 timestampMillis() 与 generateUniqueId()，
    // 导致 commit message 里的文件名与 file_path 里的不一致；这里只取一次。
    const auto filePath = makeDbRelativePath();
    const auto windowsPath = QString(filePath).replace(QLatin1Char('/'), QLatin1Char('\\'));
    const auto fileName = filePath.section(QLatin1Char('/'), -1);

    const auto command =
        QStringLiteral(
            "$c=New-Object System.IO.Pipes.NamedPipeClientStream('.', '%1', [System.IO.Pipes.PipeDirection]::In); "
            "$c.Connect(2000); "
            "$r=New-Object System.IO.StreamReader($c); "
            "$d=$r.ReadToEnd().Trim(); "
            "$r.Close(); $c.Close(); "
            "if($d){ $d | Set-Content -Path '%2' -Encoding UTF8 -NoNewline }; "
            "git add '%2'; "
            "git commit -m '提交歌曲歌词 %3'")
            .arg(tool::utils::dbPipeName(), windowsPath, fileName);

    QApplication::clipboard()->setText(command);
    _statusBar->showMessage(QStringLiteral("已复制 git 提交命令"), 5000);
}

// ---------------------------------------------------------------------------
// 导入
//   源项目的 fromLYS / QRC / YRC / KRC 均为未实现（前三个函数体是空的，
//   fromKRC 连槽都没绑），这里按各格式 to*() 的逆向逻辑补上：
//   读文件 → LyricObject::fromXXX() → toTTML() → setEditorText()。
//   之后 parse() / 导出 / 复制 / 小工具 等全部照常工作。
// ---------------------------------------------------------------------------
void MainWindow::setEditorText(const QString& text) {
    // 源项目写法就是 clear() + setPlainText()，两步都会触发 textChanged
    _editor->clear();
    _editor->setPlainText(text);
}

void MainWindow::onImportFromLYS() {
    const auto path = QFileDialog::getOpenFileName(
        this, QStringLiteral("选择 LYS 文件"), QString(), QStringLiteral("Lyricify Syllable File (*.lys)"));
    if (path.isEmpty()) {
        _statusBar->showMessage(QStringLiteral("未选择文件"), 3000);
        return;
    }

    const auto text = readUtf8File(path);
    if (text.isEmpty()) {
        _statusBar->showMessage(QStringLiteral("无法打开文件：%1").arg(path), 5000);
        return;
    }

    // 导出侧生成的翻译副文件：<dest>_trans.lrc
    const QFileInfo info(path);
    const auto trans =
        readUtf8File(info.absoluteDir().absoluteFilePath(info.completeBaseName() + QStringLiteral("_trans.lrc")));

    auto [lyric, status] = LyricObject::fromLYS(text, trans);
    if (status != LyricObject::Status::Success) {
        _statusBar->showMessage(QStringLiteral("LYS 导入失败：%1").arg(importStatusText(status)), 5000);
        return;
    }

    const auto ttml = lyric.toTTML();
    setEditorText(ttml);
    _statusBar->showMessage(QStringLiteral("已导入 %1（%2 字符）").arg(info.fileName()).arg(ttml.length()), 5000);
}

void MainWindow::onImportFromQRC() {
    const auto path = QFileDialog::getOpenFileName(
        this, QStringLiteral("选择 QRC 文件"), QString(), QStringLiteral("QQ Music Lyrics File (*.qrc)"));
    if (path.isEmpty()) {
        _statusBar->showMessage(QStringLiteral("未选择文件"), 3000);
        return;
    }

    const auto text = readUtf8File(path);
    if (text.isEmpty()) {
        _statusBar->showMessage(QStringLiteral("无法打开文件：%1").arg(path), 5000);
        return;
    }

    // 导出侧生成的副文件：<base>.translrc / <base>.romaqrc
    const QFileInfo info(path);
    const auto dir = info.absoluteDir();
    const auto base = info.completeBaseName();
    const auto trans = readUtf8File(dir.absoluteFilePath(base + QStringLiteral(".translrc")));
    const auto roma = readUtf8File(dir.absoluteFilePath(base + QStringLiteral(".romaqrc")));

    auto [lyric, status] = LyricObject::fromQRC(text, trans, roma);
    if (status != LyricObject::Status::Success) {
        _statusBar->showMessage(QStringLiteral("QRC 导入失败：%1").arg(importStatusText(status)), 5000);
        return;
    }

    const auto ttml = lyric.toTTML();
    setEditorText(ttml);
    _statusBar->showMessage(QStringLiteral("已导入 %1（%2 字符）").arg(info.fileName()).arg(ttml.length()), 5000);
}

void MainWindow::onImportFromYRC() {
    const auto path = QFileDialog::getOpenFileName(
        this, QStringLiteral("选择 YRC 文件"), QString(), QStringLiteral("Netease Cloud Music Lyrics File (*.yrc)"));
    if (path.isEmpty()) {
        _statusBar->showMessage(QStringLiteral("未选择文件"), 3000);
        return;
    }

    const auto text = readUtf8File(path);
    if (text.isEmpty()) {
        _statusBar->showMessage(QStringLiteral("无法打开文件：%1").arg(path), 5000);
        return;
    }

    const QFileInfo info(path);
    const auto trans =
        readUtf8File(info.absoluteDir().absoluteFilePath(info.completeBaseName() + QStringLiteral("_trans.lrc")));

    auto [lyric, status] = LyricObject::fromYRC(text, trans);
    if (status != LyricObject::Status::Success) {
        _statusBar->showMessage(QStringLiteral("YRC 导入失败：%1").arg(importStatusText(status)), 5000);
        return;
    }

    const auto ttml = lyric.toTTML();
    setEditorText(ttml);
    _statusBar->showMessage(QStringLiteral("已导入 %1（%2 字符）").arg(info.fileName()).arg(ttml.length()), 5000);
}

void MainWindow::onImportFromKRC() {
    // 这里不做解密：KRC 的加解密实现属于私有侧，导入只处理明文 KRC。
    // 加密的 .krc 请先用「歌词编解码 → KRC 解码」解成明文再导入。
    const auto path = QFileDialog::getOpenFileName(
        this, QStringLiteral("选择 KRC 文件"), QString(), QStringLiteral("KuGou Lyrics File (*.krc)"));
    if (path.isEmpty()) {
        _statusBar->showMessage(QStringLiteral("未选择文件"), 3000);
        return;
    }

    const auto text = readUtf8File(path);
    if (text.isEmpty()) {
        _statusBar->showMessage(QStringLiteral("无法打开文件：%1").arg(path), 5000);
        return;
    }

    auto [lyric, status] = LyricObject::fromKRC(text);
    if (status != LyricObject::Status::Success) {
        _statusBar->showMessage(QStringLiteral("KRC 导入失败：%1").arg(importStatusText(status)), 5000);
        return;
    }

    const auto ttml = lyric.toTTML();
    setEditorText(ttml);
    _statusBar->showMessage(QStringLiteral("已导入 %1（%2 字符）").arg(QFileInfo(path).fileName()).arg(ttml.length()),
                            5000);
}

void MainWindow::onImportFromFile() {
    const auto path = QFileDialog::getOpenFileName(
        this, QStringLiteral("选择文件"), QString(), QStringLiteral("Timed Text Markup Language Files (*.ttml)"));

    if (path.isEmpty()) {
        _statusBar->showMessage(QStringLiteral("未选择文件"), 3000);
        return;
    }

    QFile file(path);
    if (not file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        _statusBar->showMessage(QStringLiteral("无法打开文件：%1").arg(path), 5000);
        return;
    }

    const auto text = QString::fromUtf8(file.readAll());

    setEditorText(text);
    _statusBar->showMessage(QStringLiteral("已导入 %1（%2 字符）").arg(QFileInfo(path).fileName()).arg(text.length()),
                            5000);
}

void MainWindow::onImportFromClipboard() {
    const auto text = QApplication::clipboard()->text();
    if (text.isEmpty()) {
        _statusBar->showMessage(QStringLiteral("剪贴板为空"), 4000);
        return;
    }

    setEditorText(text);
    _statusBar->showMessage(QStringLiteral("已从剪贴板导入 %1 字符").arg(text.length()), 4000);
}

void MainWindow::onImportFromUrl() {
    const auto url =
        InputDialog::getText(this, QStringLiteral("从网络链接导入"), QStringLiteral("请输入 TTML 文件的 URL："));
    if (url.isEmpty()) {
        return;
    }

    // 源项目用局部 QNetworkAccessManager + QEventLoop 阻塞等待，10 秒超时
    QNetworkAccessManager manager;
    QNetworkReply* reply = manager.get(QNetworkRequest(QUrl(url)));

    QEventLoop loop;
    QTimer timer;
    timer.setSingleShot(true);

    connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
    connect(&timer, &QTimer::timeout, &loop, [&loop, reply]() {
        loop.quit();
        reply->abort();
    });

    _statusBar->showMessage(QStringLiteral("正在下载…"));
    timer.start(10 * 1000);
    loop.exec();

    // 超时时 timer 已失活，与源项目判断方式一致
    if (not timer.isActive()) {
        reply->deleteLater();
        _statusBar->showMessage(QStringLiteral("请求超时"), 5000);
        return;
    }

    if (reply->error() != QNetworkReply::NoError) {
        const auto reason = reply->errorString();
        reply->deleteLater();
        _statusBar->showMessage(QStringLiteral("请求出错：%1").arg(reason), 5000);
        return;
    }

    const auto content = QString::fromUtf8(reply->readAll());
    reply->deleteLater();

    setEditorText(content);
    _statusBar->showMessage(QStringLiteral("已从链接导入 %1 字符").arg(content.length()), 5000);
}

// ---------------------------------------------------------------------------
// 解析：源项目 MainWindow::parse()
//   先 compressTtml 去冗余，再 LyricObject::fromTTML。
//   结果缓存在 _lyric 里，由 onEditorTextChanged() 在文本变动时清掉。
// ---------------------------------------------------------------------------
bool MainWindow::parse() {
    if (_lyric) {
        return true;
    }

    const auto [text, compressStatus] = lyric::utils::compressTtml(_editor->toPlainText());
    if (compressStatus != lyric::utils::Status::Success) {
        // 源项目这里只提示，不中止，后续 fromTTML 还会再报具体结构错误
        _statusBar->showMessage(compressStatusText(compressStatus), 5000);
    }

    auto [lyricObject, analyseStatus] = LyricObject::fromTTML(text);
    if (analyseStatus != lyric::utils::Status::Success) {
        _statusBar->showMessage(QStringLiteral("TTML 解析失败"), 5000);
        return false;
    }

    _lyric = std::make_unique<LyricObject>(std::move(lyricObject));
    return true;
}

// ---------------------------------------------------------------------------
// 元数据 → 复制 → 预设
// ---------------------------------------------------------------------------
void MainWindow::onCopyPresetMeta() {
    if (not parse()) {
        return;
    }

    const auto metas = _lyric->getPresetMeta();
    if (metas.isEmpty()) {
        _statusBar->showMessage(QStringLiteral("没有可复制的预设元数据"), 4000);
        return;
    }

    QStringList buffer;

    if (metas.contains(QStringLiteral("ttmlAuthorGithubLogin"))) {
        buffer.push_back(QStringLiteral("### 歌词作者"));
        for (const auto& author : metas.value(QStringLiteral("ttmlAuthorGithubLogin"))) {
            buffer.push_back(QStringLiteral("- @") + author);
        }
        buffer.push_back(QString());
    }

    for (const auto& [key, alias] : kPresetMetaNames) {
        if (metas.contains(key)) {
            buffer.push_back(QStringLiteral("### ") + alias);
            for (const auto& meta : metas.value(key)) {
                buffer.push_back(QStringLiteral("- `%1`").arg(meta));
            }
        }
        buffer.push_back(QString());
    }

    static const QRegularExpression kEmptyLine(QStringLiteral(R"(\n{3,})"));
    const auto markdown = buffer.join(QLatin1Char('\n')).trimmed().replace(kEmptyLine, QStringLiteral("\n\n")) +
                          QStringLiteral("\n\n### 备注\n\n");

    QApplication::clipboard()->setText(markdown);
    _statusBar->showMessage(QStringLiteral("复制成功"), 3000);
}

// ---------------------------------------------------------------------------
// 元数据 → 复制 → 其它（扩展元数据表格）
// ---------------------------------------------------------------------------
void MainWindow::onCopyExtraMeta() {
    if (not parse()) {
        return;
    }

    const auto metas = _lyric->getExtraMeta();

    QStringList buffer{
        QStringLiteral("扩展元数据："), QStringLiteral("| *key* | *value* |"), QStringLiteral("| -: | :- |")};

    for (const auto& [key, value] : metas) {
        buffer.push_back(QStringLiteral("| **%1** | `%2` |").arg(key, value));
    }

    QApplication::clipboard()->setText(buffer.join(QLatin1Char('\n')));
    _statusBar->showMessage(QStringLiteral("复制成功"), 3000);
}

// ---------------------------------------------------------------------------
// 元数据 → 复制 → 作词
// ---------------------------------------------------------------------------
void MainWindow::onCopySongWriter() {
    if (not parse()) {
        return;
    }

    const auto writers = _lyric->getSongWriter();

    QStringList buffer{QStringLiteral("| **创作者** |"), QStringLiteral("| :-: |")};
    for (const auto& writer : writers) {
        buffer.push_back(QStringLiteral("| `%1` |").arg(writer));
    }

    QApplication::clipboard()->setText(buffer.join(QLatin1Char('\n')));
    _statusBar->showMessage(QStringLiteral("复制成功"), 3000);
}

// ---------------------------------------------------------------------------
// 小工具 → 翻译/音译转逐行
//   纯正则 + lyric::utils::toLineTrans，不经过 LyricObject
// ---------------------------------------------------------------------------
void MainWindow::onToLineTrans() {
    auto text = _editor->toPlainText();
    if (text.isEmpty()) {
        _statusBar->showMessage(QStringLiteral("编辑器为空"), 3000);
        return;
    }

    // 每轮重新匹配当前 text，倒序替换以避免下标漂移
    const auto convertAll = [&text](const QRegularExpression& pattern, lyric::utils::SubType subType) {
        std::list<QRegularExpressionMatch> matches;
        auto it = pattern.globalMatch(text);
        while (it.hasNext()) {
            matches.push_back(it.next());
        }
        matches.reverse();

        for (const auto& match : matches) {
            // toLineTrans 的第一个参数是非 const 引用，不能直接传 captured() 的临时值
            auto xmlText = match.captured();
            const auto converted = lyric::utils::toLineTrans(xmlText, subType);
            text.replace(match.capturedStart(), match.capturedLength(), converted);
        }
    };

    // (?!s) 排除 <translations> / <transliterations> 这类容器标签
    static const QRegularExpression kTranslation(QStringLiteral(R"(<translation(?!s)[^>]*>.*?</translation>)"),
                                                 QRegularExpression::DotMatchesEverythingOption |
                                                     QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression kTransliteration(
        QStringLiteral(R"(<transliteration(?!s)[^>]*>.*?</transliteration>)"),
        QRegularExpression::DotMatchesEverythingOption | QRegularExpression::CaseInsensitiveOption);

    convertAll(kTranslation, lyric::utils::SubType::Translation);
    convertAll(kTransliteration, lyric::utils::SubType::Transliteration);

    _editor->setPlainText(text);
    _statusBar->showMessage(QStringLiteral("已转为逐行格式"), 3000);
}

// ---------------------------------------------------------------------------
// 小工具 → 移除标注（注音）
// ---------------------------------------------------------------------------
void MainWindow::onRemoveRuby() {
    if (not parse()) {
        return;
    }

    _lyric->removeRuby();
    // setPlainText 会触发 textChanged，_lyric 缓存随之失效，与源项目一致
    _editor->setPlainText(_lyric->toTTML());
    _statusBar->showMessage(QStringLiteral("已移除标注"), 3000);
}

// ---------------------------------------------------------------------------
// 元数据 → 查询另一 Qmid
//   源项目：QInputDialog 输入 ID → tool::utils::getQids() → 再用 QInputDialog
//   把结果回显。这里查询逻辑走 src/utils/qq_music.h，展示换成 Ela 输入框，
//   并顺带把结果复制到剪贴板。
// ---------------------------------------------------------------------------
void MainWindow::onQueryAnotherQid() {
    const auto videoId = InputDialog::getText(
        this, QStringLiteral("查询另一 Qmid"), QStringLiteral("输入 QQ 音乐 ID（songmid 或 songid）："));
    if (videoId.isEmpty()) {
        return;
    }

    _statusBar->showMessage(QStringLiteral("正在查询…"));
    const auto otherQids = tool::utils::queryOtherQids(videoId);

    if (otherQids.isEmpty()) {
        _statusBar->showMessage(QStringLiteral("查询失败：无法获取该 ID 的歌曲信息"), 5000);
        return;
    }

    const auto joined = otherQids.join(QStringLiteral(", "));
    QApplication::clipboard()->setText(joined);

    // 结果回显：与源项目一样用输入框，但它们这里已经顺手进了剪贴板
    InputDialog::getText(this, QStringLiteral("查询结果"), QStringLiteral("查询结果（已复制到剪贴板）："), joined);
    _statusBar->showMessage(QStringLiteral("查询完成，已复制到剪贴板"), 4000);
}

// ---------------------------------------------------------------------------
// 元数据 → 从分享链接查询
//   输入 QQ 音乐分享短链（https://c6.y.qq.com/base/fcgi-bin/u?__=xxxx），
//   解析出 songid / songmid / 歌名，并与「查询另一 Qmid」联动：
//   把另一形式的 ID 也一并查出来展示。
// ---------------------------------------------------------------------------
void MainWindow::onResolveShareLink() {
    const auto shareUrl = InputDialog::getText(this,
                                               QStringLiteral("从分享链接查询"),
                                               QStringLiteral("粘贴 QQ 音乐分享链接："),
                                               QStringLiteral("https://c6.y.qq.com/base/fcgi-bin/u?__="));

    if (shareUrl.isEmpty()) {
        return;
    }

    _statusBar->showMessage(QStringLiteral("正在解析分享链接…"));

    const auto ids = tool::utils::resolveShareLink(shareUrl);
    if (not ids.isValid()) {
        _statusBar->showMessage(QStringLiteral("解析失败：链接里没有找到歌曲 ID"), 5000);
        return;
    }

    // 弹框内容：songid / songmid 逐行可复制；歌名放到对话框标题。
    // 不再调 queryOtherQids 查「另一 Qmid」—— songid 与 songmid 已经分别从
    // 重定向地址和官方接口拿到，再查一次得到的必然是两者之一，属于重复展示。
    QStringList plainRows;

    QList<QPair<QString, QString>> copyableRows;
    copyableRows << qMakePair(QStringLiteral("songid"),
                              ids.songId.isEmpty() ? QStringLiteral("(未解析到)") : ids.songId);
    copyableRows << qMakePair(QStringLiteral("songmid"),
                              ids.songMid.isEmpty() ? QStringLiteral("(未解析到)") : ids.songMid);

    const auto dialogTitle = ids.title.isEmpty() ? QStringLiteral("解析结果") : ids.title;

    _statusBar->showMessage(QStringLiteral("解析完成"), 4000);

    CopyableRowsDialog::show(this, dialogTitle, plainRows, copyableRows);
}

// ---------------------------------------------------------------------------
// 小工具 → 格式化时间戳
//   源项目：TimeFormatDialog 选三项 → 对 dur / begin / end 调 formatTime()。
// ---------------------------------------------------------------------------
void MainWindow::onFormatTime() {
    auto text = _editor->toPlainText();
    if (text.isEmpty()) {
        _statusBar->showMessage(QStringLiteral("编辑器为空，无需格式化"), 3000);
        return;
    }

    TimeFormatDialog dialog(this);
    dialog.moveToCenter();
    if (dialog.exec() != QDialog::Accepted) {
        return;
    }

    for (const auto* key : {"dur", "begin", "end"}) {
        if (not tool::utils::reformatTtmlAttribute(
                text, QString::fromLatin1(key), dialog.toLong, dialog.toCenti, dialog.toDot)) {
            _statusBar->showMessage(
                QStringLiteral("格式化 %1 失败：存在无法解析的时间码").arg(QString::fromLatin1(key)), 5000);
            return;
        }
    }

    _editor->setPlainText(text);
    _statusBar->showMessage(QStringLiteral("时间格式已更新"), 3000);
}

// ---------------------------------------------------------------------------
// 拖入 .ttml 文件（由 TtmlEditor 发出信号）
// ---------------------------------------------------------------------------
void MainWindow::onTtmlFileDropped(const QString& filePath) {
    QFile file(filePath);
    if (not file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        _statusBar->showMessage(QStringLiteral("无法打开文件：%1").arg(filePath), 5000);
        return;
    }

    const auto text = QString::fromUtf8(file.readAll());
    setEditorText(text);
    _statusBar->showMessage(
        QStringLiteral("已拖入 %1（%2 字符）").arg(QFileInfo(filePath).fileName()).arg(text.length()), 5000);
}

// ---------------------------------------------------------------------------
// 复制 → TTML（无参数格式的样板）
// ---------------------------------------------------------------------------
void MainWindow::onCopyAsTTML() {
    if (not parse()) {
        return;
    }

    QApplication::clipboard()->setText(_lyric->toTTML());
    _statusBar->showMessage(QStringLiteral("已复制 TTML"), 3000);
}

// ---------------------------------------------------------------------------
// 复制 → LRC（带参数格式的样板：需要先选额外信息）
//   源项目：用 QInputDialog::getItem 选「无 / 音译 / 翻译」，
//   把选中的整个字符串作为 extra 传给 toLRC()。
// ---------------------------------------------------------------------------
void MainWindow::onCopyAsLRC() {
    if (not parse()) {
        return;
    }

    // 额外信息选项与导出 LRC 共用 askLrcExtra()
    const auto extra = askLrcExtra();
    if (not extra.has_value()) {
        _statusBar->showMessage(QStringLiteral("取消选择额外信息"), 3000);
        return;
    }

    QApplication::clipboard()->setText(_lyric->toLRC(extra.value()));
    _statusBar->showMessage(extra.value().isEmpty() or extra.value() == QStringLiteral("无")
                                ? QStringLiteral("已复制 LRC")
                                : QStringLiteral("已复制 LRC（%1）").arg(extra.value()),
                            3000);
}

// ---------------------------------------------------------------------------
// 复制 → ASS（另一个无参数格式）
// ---------------------------------------------------------------------------
void MainWindow::onCopyAsASS() {
    if (not parse()) {
        return;
    }

    QApplication::clipboard()->setText(_lyric->toASS());
    _statusBar->showMessage(QStringLiteral("已复制 ASS"), 3000);
}

// ---------------------------------------------------------------------------
// 复制 → QRC（参数与返回值最多的一个：toQRC(ts_lang, roma_lang) 返回三段）
//
// toQRC 的三段依次是：
//   get<0> = getLRCHead() + "\n\n" + 原文行  —— 主内容
//   get<1> = 按 ts_lang 取出的翻译行（语言不存在则空）
//   get<2> = 按 roma_lang 取出的音译行（语言不存在则空）
//
// 源项目的「复制 → QRC」就是传两个空字符串、只复制第一段：
//   const auto text = this->_lyric->toQRC("", "");
//   QApplication::clipboard()->setText(std::get<0>(text));
// 传空语言 → contains() 查不到 → 翻译/音译两段为空，所以等价于只拿正文。
// 真正用满两个参数的是「导出 → QRC」：它先算好 ts_lang / roma_lang，
// 多语言时弹 LangSelectDialog 选，然后写 orig / trans / roma 三个文件。
// ---------------------------------------------------------------------------
void MainWindow::onCopyAsQRC() {
    if (not parse()) {
        return;
    }

    const auto qrc = _lyric->toQRC(QString(), QString());
    QApplication::clipboard()->setText(std::get<0>(qrc));
    _statusBar->showMessage(QStringLiteral("已复制 QRC"), 3000);
}

// 复制 → AMLL
void MainWindow::onCopyAsAMLL() {
    if (not parse()) {
        return;
    }

    QApplication::clipboard()->setText(_lyric->toAMLL());
    _statusBar->showMessage(QStringLiteral("已复制 AMLL"), 3000);
}

// 复制 → SPL
void MainWindow::onCopyAsSPL() {
    if (not parse()) {
        return;
    }

    QApplication::clipboard()->setText(_lyric->toSPL());
    _statusBar->showMessage(QStringLiteral("已复制 SPL"), 3000);
}

// 复制 → TXT
void MainWindow::onCopyAsTXT() {
    if (not parse()) {
        return;
    }

    QApplication::clipboard()->setText(_lyric->toTXT());
    _statusBar->showMessage(QStringLiteral("已复制 TXT"), 3000);
}

// 复制 → LYS
//   源项目：toLYS("") 取 .first。返回的 pair 是（原文部分, 翻译部分）。
void MainWindow::onCopyAsLYS() {
    if (not parse()) {
        return;
    }

    const auto lys = _lyric->toLYS(QString());
    QApplication::clipboard()->setText(lys.first);
    _statusBar->showMessage(QStringLiteral("已复制 LYS"), 3000);
}

// 复制 → YRC
void MainWindow::onCopyAsYRC() {
    if (not parse()) {
        return;
    }

    const auto yrc = _lyric->toYRC(QString());
    QApplication::clipboard()->setText(yrc.first);
    _statusBar->showMessage(QStringLiteral("已复制 YRC"), 3000);
}

// 复制 → KRC：与导出一样，选择内嵌的翻译和音译语言。
void MainWindow::onCopyAsKRC() {
    if (not parse()) {
        return;
    }

    QString transLang;
    QString romaLang;
    const auto transLangs = _lyric->getTransLangs();
    const auto romaLangs = _lyric->getRomaLangs();
    if (not transLangs.isEmpty() or not romaLangs.isEmpty()) {
        LangSelectDialog dialog(this, transLangs, romaLangs);
        dialog.moveToCenter();
        if (dialog.exec() != QDialog::Accepted) {
            _statusBar->showMessage(QStringLiteral("取消选择"), 3000);
            return;
        }
        transLang = dialog.getTransLang();
        romaLang = dialog.getRomanLang();
    }

    QApplication::clipboard()->setText(_lyric->toKRC(transLang, romaLang));
    _statusBar->showMessage(QStringLiteral("已复制 KRC"), 3000);
}

// ---------------------------------------------------------------------------
// 歌词编解码：KRC（4 字节头 + 16 字节密钥循环异或 + zlib）
// ---------------------------------------------------------------------------
void MainWindow::onDecodeKrc() {
    const auto path = QFileDialog::getOpenFileName(
        this, QStringLiteral("选择 KRC 文件"), QString(), QStringLiteral("KuGou Lyrics File (*.krc)"));
    if (path.isEmpty()) {
        _statusBar->showMessage(QStringLiteral("未选择文件"), 3000);
        return;
    }

    QFile file(path);
    if (not file.open(QIODevice::ReadOnly)) {
        _statusBar->showMessage(QStringLiteral("无法打开文件：%1").arg(path), 5000);
        return;
    }

    const auto raw = file.readAll();

    QString error;
    const auto plain = tool::utils::decodeKrc(raw, &error);
    if (plain.isEmpty()) {
        _statusBar->showMessage(QStringLiteral("KRC 解码失败：%1").arg(error), 5000);
        return;
    }

    // 解码结果不进编辑器，直接写到源文件旁的 <原名>.decode.krc
    // 后续「KRC 编码」可直接选这份文件，默认输出为 <原名>.encode.krc
    const QFileInfo srcInfo(path);
    const auto decodePath =
        srcInfo.absoluteDir().absoluteFilePath(srcInfo.completeBaseName() + QStringLiteral(".decode.krc"));

    QFile out(decodePath);
    const bool saved = out.open(QIODevice::WriteOnly) and out.write(plain) == plain.size();

    if (saved) {
        _statusBar->showMessage(QStringLiteral("KRC 解码完成：%1（%2 字节 → %3 字符）→ %4")
                                    .arg(srcInfo.fileName())
                                    .arg(raw.size())
                                    .arg(QString::fromUtf8(plain).size())
                                    .arg(QFileInfo(decodePath).fileName()),
                                5000);
    } else {
        _statusBar->showMessage(QStringLiteral("KRC 解码完成，但写入 %1 失败").arg(decodePath), 5000);
    }
}

void MainWindow::onEncodeKrc() {
    // 源文件而不是编辑器：编辑器里放的是 TTML，不是 KRC 的明文
    const auto srcPath = QFileDialog::getOpenFileName(this,
                                                      QStringLiteral("选择要编码的文件"),
                                                      QString(),
                                                      QStringLiteral("KuGou Lyrics File (*.krc);;所有文件 (*)"));
    if (srcPath.isEmpty()) {
        _statusBar->showMessage(QStringLiteral("未选择文件"), 3000);
        return;
    }

    QFile in(srcPath);
    if (not in.open(QIODevice::ReadOnly)) {
        _statusBar->showMessage(QStringLiteral("无法打开文件：%1").arg(srcPath), 5000);
        return;
    }

    const auto text = QString::fromUtf8(in.readAll());
    if (text.isEmpty()) {
        _statusBar->showMessage(QStringLiteral("源文件为空，无法编码"), 3000);
        return;
    }

    QString error;
    const auto encoded = tool::utils::encodeKrc(text, &error);
    if (encoded.isEmpty()) {
        _statusBar->showMessage(QStringLiteral("KRC 编码失败：%1").arg(error), 5000);
        return;
    }

    // 默认输出名：源文件名去掉扩展名，再剥掉已有的 .decode / .encode 尾巴，
    // 然后拼上 .encode.krc。往返多次也不会越拼越长。
    const QFileInfo srcInfo(srcPath);
    auto baseName = srcInfo.completeBaseName();
    while (baseName.endsWith(QStringLiteral(".decode")) or baseName.endsWith(QStringLiteral(".encode"))) {
        baseName.chop(7); // ".decode" 与 ".encode" 均为 7 个字符
    }
    const auto defaultOut = srcInfo.absoluteDir().absoluteFilePath(baseName + QStringLiteral(".encode.krc"));

    const auto path = QFileDialog::getSaveFileName(this,
                                                   QStringLiteral("保存 KRC 文件"),
                                                   defaultOut,
                                                   QStringLiteral("KuGou Lyrics File (*.krc)"));
    if (path.isEmpty()) {
        _statusBar->showMessage(QStringLiteral("未选择文件"), 3000);
        return;
    }

    // KRC 是二进制格式，不能带 QIODevice::Text（否则换行会被转换）
    QFile file(path);
    if (not file.open(QIODevice::WriteOnly)) {
        _statusBar->showMessage(QStringLiteral("无法写入文件：%1").arg(path), 5000);
        return;
    }
    file.write(encoded);

    _statusBar->showMessage(
        QStringLiteral("KRC 编码完成：%1（%2 字节）").arg(QFileInfo(path).fileName()).arg(encoded.size()), 4000);
}

// ---------------------------------------------------------------------------
// 导出辅助
// ---------------------------------------------------------------------------
bool MainWindow::askConfirm(const QString& message, const QString& acceptText) {
    // 用 ElaContentDialog 取代 QMessageBox::question：居中 + 带遮罩，与整体风格一致。
    // setCentralWidget 会替换它默认的标题/副标题，直接放提示文本。
    ElaContentDialog dialog(this);

    auto* text = new ElaText(message, 14);
    text->setIsWrapAnywhere(true);
    dialog.setCentralWidget(text);

    dialog.setLeftButtonText(QStringLiteral("取消"));
    dialog.setRightButtonText(acceptText);

    bool accepted = false;
    connect(&dialog, &ElaContentDialog::rightButtonClicked, &dialog, [&dialog, &accepted]() {
        accepted = true;
        dialog.accept();
    });
    connect(&dialog, &ElaContentDialog::leftButtonClicked, &dialog, &QDialog::reject);

    dialog.exec();
    return accepted;
}

bool MainWindow::writeTextFile(const QString& path, const QString& content) {
    QFile file(path);
    if (not file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        _statusBar->showMessage(QStringLiteral("无法打开文件：%1").arg(path), 5000);
        return false;
    }

    file.write(content.toUtf8());
    return true;
}

bool MainWindow::saveTextToFile(const QString& defaultFileName, const QString& filter, const QString& content) {
    const auto path = QFileDialog::getSaveFileName(this, QStringLiteral("选择文件"), defaultFileName, filter);
    if (path.isEmpty()) {
        _statusBar->showMessage(QStringLiteral("未选择文件"), 3000);
        return false;
    }

    if (not writeTextFile(path, content)) {
        return false;
    }

    _statusBar->showMessage(QStringLiteral("已导出：%1").arg(QFileInfo(path).fileName()), 4000);
    return true;
}

std::optional<QString> MainWindow::askLrcExtra() {
    QStringList options{QStringLiteral("无")};

    if (_lyric->haveRoman()) {
        for (const auto& lang : _lyric->getRomaLangs()) {
            options.push_back(QStringLiteral("x-roman - 音译 - lang:%1").arg(lang));
        }
    }

    if (_lyric->haveTrans()) {
        for (const auto& lang : _lyric->getTransLangs()) {
            options.push_back(QStringLiteral("x-trans - 翻译 - lang:%1").arg(lang));
        }
    }

    // 只有「无」一个选项时不必弹框
    if (options.size() <= 1) {
        return QString();
    }

    const auto selected = SelectDialog::getItem(
        this, QStringLiteral("选择额外信息"), QStringLiteral("选择要写入 LRC 的额外信息："), options);
    if (not selected.has_value()) {
        return std::nullopt;
    }

    return selected.value();
}

std::optional<QString> MainWindow::askSubLanguage(const QString& title, const QStringList& langs) {
    // 与 LangSelectDialog 一样，第一项固定是「不导出」（此处表示不生成副文件）
    QStringList options{QStringLiteral("不导出")};
    options << langs;

    const auto selected = SelectDialog::getItem(this, title, QStringLiteral("选择副文件要写入的语言："), options);
    if (not selected.has_value()) {
        return std::nullopt;
    }

    if (selected.value() == QStringLiteral("不导出")) {
        return QString();
    }

    return selected.value();
}

// ---------------------------------------------------------------------------
// 导出：单文件格式（TTML / AMLL / ASS / SPL / KRC / TXT）
// ---------------------------------------------------------------------------
void MainWindow::onExportTTML() {
    if (not parse()) {
        return;
    }

    saveTextToFile(_lyric->getTitle(QStringLiteral("ttml")),
                   QStringLiteral("Timed Text Markup Language File (*.ttml)"),
                   _lyric->toTTML());
}

void MainWindow::onExportAMLL() {
    if (not parse()) {
        return;
    }

    // 源项目这里默认名与过滤器都用的 ttml
    saveTextToFile(_lyric->getTitle(QStringLiteral("ttml")),
                   QStringLiteral("Timed Text Markup Language File (*.ttml)"),
                   _lyric->toAMLL());
}

void MainWindow::onExportASS() {
    if (not parse()) {
        return;
    }

    saveTextToFile(_lyric->getTitle(QStringLiteral("ass")),
                   QStringLiteral("Advanced SubStation Alpha File (*.ass)"),
                   _lyric->toASS());
}

void MainWindow::onExportSPL() {
    if (not parse()) {
        return;
    }

    // 源项目：默认名用 lrc 后缀，过滤器是 spl
    saveTextToFile(
        _lyric->getTitle(QStringLiteral("lrc")), QStringLiteral("Salt Player Lyric File (*.spl)"), _lyric->toSPL());
}

void MainWindow::onExportKRC() {
    if (not parse()) {
        return;
    }

    // 与 QRC 导出同样的语言选择：只要存在翻译或音译就弹框，可选「不导出」
    QString transLang;
    QString romaLang;
    const auto transLangs = _lyric->getTransLangs();
    const auto romaLangs = _lyric->getRomaLangs();

    if (not transLangs.isEmpty() or not romaLangs.isEmpty()) {
        LangSelectDialog dialog(this, transLangs, romaLangs);
        dialog.moveToCenter();
        if (dialog.exec() != QDialog::Accepted) {
            _statusBar->showMessage(QStringLiteral("取消选择"), 3000);
            return;
        }
        transLang = dialog.getTransLang();
        romaLang = dialog.getRomanLang();
    }

    _statusBar->showMessage(QStringLiteral("KRC 生成中"));
    const auto content = _lyric->toKRC(transLang, romaLang);

    saveTextToFile(_lyric->getTitle(QStringLiteral("krc")),
                   QStringLiteral("KuGou Lyrics File (*.krc)"),
                   content);
}

void MainWindow::onExportTXT() {
    if (not parse()) {
        return;
    }

    saveTextToFile(_lyric->getTitle(QStringLiteral("txt")), QStringLiteral("Text File (*.txt)"), _lyric->toTXT());
}

// ---------------------------------------------------------------------------
// 导出：LRC（需要选额外信息）
// ---------------------------------------------------------------------------
void MainWindow::onExportLRC() {
    if (not parse()) {
        return;
    }

    const auto extra = askLrcExtra();
    if (not extra.has_value()) {
        _statusBar->showMessage(QStringLiteral("取消选择额外信息"), 3000);
        return;
    }

    saveTextToFile(
        _lyric->getTitle(QStringLiteral("lrc")), QStringLiteral("Lyric File (*.lrc)"), _lyric->toLRC(extra.value()));
}

// ---------------------------------------------------------------------------
// 导出：LYS / YRC（主文件 + 可选副文件）
//   toLYS(lang) / toYRC(lang) 返回 pair（原文, 翻译）。
//   副文件名按源项目规则：<主文件名>_trans.lrc
// ---------------------------------------------------------------------------
void MainWindow::onExportLYS() {
    if (not parse()) {
        return;
    }

    static const QString kFilter = QStringLiteral("Lyricify Syllable File (*.lys)");

    while (true) {
        const auto filePath = QFileDialog::getSaveFileName(
            this, QStringLiteral("选择文件"), _lyric->getTitle(QStringLiteral("lys")), kFilter);
        if (filePath.isEmpty()) {
            _statusBar->showMessage(QStringLiteral("未选择文件"), 3000);
            return;
        }

        const QFileInfo fileInfo(filePath);
        // completeBaseName：歌名里带 "(feat. XXX)" 这类点时不会被截断
        const auto baseName = fileInfo.completeBaseName();
        const auto tsPath = fileInfo.absoluteDir().absoluteFilePath(QStringLiteral("%1_trans.lrc").arg(baseName));

        if (_lyric->getSubLangs().isEmpty() and not QFileInfo::exists(tsPath)) {
            // 没有副文件要写，不必问覆盖
        }
        elif (QFileInfo::exists(tsPath)) {
            if (not askConfirm(QStringLiteral("文件 %1 已存在，确定要覆盖吗？").arg(tsPath), QStringLiteral("覆盖"))) {
                continue; // 回到选文件
            }
        }

        // 语言：多语言时弹选择（含「不导出」）
        QString lang;
        const auto subLangs = _lyric->getSubLangs();
        if (subLangs.isEmpty()) {
            lang = QString();
        } else {
            const auto selected = askSubLanguage(QStringLiteral("选择语言"), subLangs);
            if (not selected.has_value()) {
                _statusBar->showMessage(QStringLiteral("取消选择语言"), 3000);
                return;
            }
            lang = selected.value();
        }

        _statusBar->showMessage(QStringLiteral("LYS 生成中"));

        const auto [orig, ts] = _lyric->toLYS(lang);

        if (not writeTextFile(filePath, orig)) {
            return;
        }
        if (not ts.isEmpty() and not writeTextFile(tsPath, ts)) {
            return;
        }

        _statusBar->showMessage(QStringLiteral("LYS 生成完成：%1").arg(fileInfo.fileName()), 4000);
        return;
    }
}

void MainWindow::onExportYRC() {
    if (not parse()) {
        return;
    }

    static const QString kFilter = QStringLiteral("Netease Cloud Music Lyrics File (*.yrc)");

    while (true) {
        const auto filePath = QFileDialog::getSaveFileName(
            this, QStringLiteral("选择文件"), _lyric->getTitle(QStringLiteral("yrc")), kFilter);
        if (filePath.isEmpty()) {
            _statusBar->showMessage(QStringLiteral("未选择文件"), 3000);
            return;
        }

        const QFileInfo fileInfo(filePath);
        const auto baseName = fileInfo.completeBaseName();
        const auto tsPath = fileInfo.absoluteDir().absoluteFilePath(QStringLiteral("%1_trans.lrc").arg(baseName));

        if (_lyric->getSubLangs().isEmpty() and not QFileInfo::exists(tsPath)) {
            // 没有副文件要写，不必问覆盖
        }
        elif (QFileInfo::exists(tsPath)) {
            if (not askConfirm(QStringLiteral("文件 %1 已存在，确定要覆盖吗？").arg(tsPath), QStringLiteral("覆盖"))) {
                continue;
            }
        }

        QString lang;
        const auto subLangs = _lyric->getSubLangs();
        if (subLangs.isEmpty()) {
            lang = QString();
        } else {
            const auto selected = askSubLanguage(QStringLiteral("选择语言"), subLangs);
            if (not selected.has_value()) {
                _statusBar->showMessage(QStringLiteral("取消选择语言"), 3000);
                return;
            }
            lang = selected.value();
        }

        _statusBar->showMessage(QStringLiteral("YRC 生成中"));

        const auto [orig, ts] = _lyric->toYRC(lang);

        if (not writeTextFile(filePath, orig)) {
            return;
        }
        if (not ts.isEmpty() and not writeTextFile(tsPath, ts)) {
            return;
        }

        _statusBar->showMessage(QStringLiteral("YRC 生成完成：%1").arg(fileInfo.fileName()), 4000);
        return;
    }
}

// ---------------------------------------------------------------------------
// 导出 → QRC
//   源项目 on_toQRC_triggered：选主文件 → 分别确认 .translrc / .romaqrc 是否覆盖
//   → 选语言（多语言时弹 LangSelectDialog）→ toQRC 得三段 → 写最多三个文件。
//   源项目用 goto select_qrc 回到选文件，这里用 while 循环实现同样语义。
// ---------------------------------------------------------------------------
void MainWindow::onExportQRC() {
    if (not parse()) {
        return;
    }

    while (true) {
        const auto filePath = QFileDialog::getSaveFileName(this,
                                                           QStringLiteral("选择文件"),
                                                           _lyric->getTitle(QStringLiteral("qrc")),
                                                           QStringLiteral("QQ Music Lyrics File (*.qrc)"));
        if (filePath.isEmpty()) {
            _statusBar->showMessage(QStringLiteral("未选择文件"), 3000);
            return;
        }

        const QFileInfo fileInfo(filePath);
        const auto dir = fileInfo.absoluteDir();
        // 必须用 completeBaseName 而不是 baseName：
        // baseName() 遇到第一个 '.' 就截断，歌名里带 "(feat. XXX)" 这类点时，
        // 「一颗方糖悬滞的时间 (feat. 阿兰·达瓦卓玛).qrc」会被算成
        // 「一颗方糖悬滞的时间 (feat」，于是生成
        // 「一颗方糖悬滞的时间 (feat.translrc」这种错名字。
        // completeBaseName() 只去掉最后一个扩展名，后者才是对的。
        const auto baseName = fileInfo.completeBaseName();
        const auto tsPath = dir.absoluteFilePath(QStringLiteral("%1.translrc").arg(baseName));
        const auto romaPath = dir.absoluteFilePath(QStringLiteral("%1.romaqrc").arg(baseName));

        // 覆盖确认；用户取消就回到「选文件」那一步（对应源项目的 goto select_qrc）
        bool needReselect = false;

        if (_lyric->haveTrans() and QFileInfo::exists(tsPath)) {
            if (not askConfirm(QStringLiteral("文件 %1 已存在，确定要覆盖吗？").arg(tsPath), QStringLiteral("覆盖"))) {
                needReselect = true;
            }
        }

        if (not needReselect and _lyric->haveRoman() and QFileInfo::exists(romaPath)) {
            if (not askConfirm(QStringLiteral("文件 %1 已存在，确定要覆盖吗？").arg(romaPath),
                               QStringLiteral("覆盖"))) {
                needReselect = true;
            }
        }

        if (needReselect) {
            continue;
        }

        // 语言选择
        // 与源项目的一个差异：源项目在「翻译与子语言各只有 1 个」时直接取用不询问，
        // 那样用户就没有机会跳过导出。既然下拉里加了「不导出」，
        // 这里改成只要存在翻译或音译就弹框，让两项都能单独选择是否导出。
        QString transLang;
        QString romaLang;
        const auto transLangs = _lyric->getTransLangs();
        const auto romaLangs = _lyric->getRomaLangs();

        if (not transLangs.isEmpty() or not romaLangs.isEmpty()) {
            LangSelectDialog dialog(this, transLangs, romaLangs);
            dialog.moveToCenter();
            if (dialog.exec() != QDialog::Accepted) {
                _statusBar->showMessage(QStringLiteral("取消选择"), 3000);
                return;
            }
            transLang = dialog.getTransLang();
            romaLang = dialog.getRomanLang();
        }

        _statusBar->showMessage(QStringLiteral("QRC 生成中"));

        const auto [origText, transText, romaText] = _lyric->toQRC(transLang, romaLang);

        if (not writeTextFile(filePath, origText)) {
            return;
        }
        if (not transText.isEmpty() and not writeTextFile(tsPath, transText)) {
            return;
        }
        if (not romaText.isEmpty() and not writeTextFile(romaPath, romaText)) {
            return;
        }

        _statusBar->showMessage(QStringLiteral("QRC 生成完成：%1").arg(fileInfo.fileName()), 4000);
        return;
    }
}

// ---------------------------------------------------------------------------
// 繁简转换
//   源项目 on_actions2t / on_actiont2s：把文本当 XML 解析 → 递归转换文本节点 →
//   doc.toString(-1) 写回。两个方向只差一个转换器，所以共用一个实现。
// ---------------------------------------------------------------------------
bool MainWindow::convertTextNodes(const tool::utils::OpenCCConverter& converter) {
    if (not converter.isValid()) {
        _statusBar->showMessage(QStringLiteral("繁简转换不可用：OpenCC 实例创建失败"), 5000);
        return false;
    }

    const auto text = _editor->toPlainText();
    if (text.isEmpty()) {
        _statusBar->showMessage(QStringLiteral("编辑器为空"), 3000);
        return false;
    }

    QDomDocument document;
    const auto parseResult = document.setContent(text, QDomDocument::ParseOption::PreserveSpacingOnlyNodes);
    if (not parseResult) {
        _statusBar->showMessage(
            QStringLiteral("TTML 解析失败（第 %1 行）：%2").arg(parseResult.errorLine).arg(parseResult.errorMessage),
            6000);
        return false;
    }

    // QDomDocument 继承 QDomNode，可以直接传引用
    transformTextNodes(document, converter);

    setEditorPlainTextKeepScroll(_editor, document.toString(-1));
    return true;
}

// 繁简转换：
//   优先走「与现成的简繁翻译互换」——TTML 里若已有目标文字的翻译（逐字 or 逐行），
//   就按时间戳/字符顺序把原文和译文对调，并交换 <tt> 与 translation 的 xml:lang，
//   避免 OpenCC 词级转换把歌名、人名改错。
//   找不到对应翻译时，回退到原来的 OpenCC 整段转换。
void MainWindow::convertScript(const bool to_traditional) {
    const auto text = _editor->toPlainText();
    if (text.isEmpty()) {
        _statusBar->showMessage(QStringLiteral("编辑器为空"), 3000);
        return;
    }

    const auto& converter = to_traditional ? *_s2tConverter : *_t2sConverter;

    const auto [compressed, compressStatus] = lyric::utils::compressTtml(text);
    if (compressStatus == lyric::utils::Status::Success) {
        auto [lyric, status] = LyricObject::fromTTML(compressed);
        if (status == LyricObject::Status::Success) {
            // 优先与现成翻译互换；没有对应翻译时用 OpenCC 生成一份目标文字的逐字翻译再互换
            const bool converted = converter.isValid()
                ? lyric.convertByTranslation(
                      to_traditional, [&converter](const QString& input) { return converter.convert(input); })
                : lyric.convertByTranslation(to_traditional);

            if (converted) {
                setEditorPlainTextKeepScroll(_editor, lyric.toTTML());
                _statusBar->showMessage(to_traditional ? QStringLiteral("已简转繁") : QStringLiteral("已繁转简"),
                                        3000);
                return;
            }
        }
    }

    if (convertTextNodes(converter)) {
        _statusBar->showMessage(to_traditional ? QStringLiteral("已简转繁") : QStringLiteral("已繁转简"), 3000);
    }
}

void MainWindow::onToTraditional() {
    convertScript(true);
}

void MainWindow::onToSimplified() {
    convertScript(false);
}

// ---------------------------------------------------------------------------
// 工具条：偏移
//   源项目 on_offsetButton_clicked：对 dur / begin / end 三组时间码依次平移。
//   时间码的解析与格式化走 lyric 库的 LyricTime，与源项目一致。
// ---------------------------------------------------------------------------
void MainWindow::onApplyOffset() {
    const auto text = _editor->toPlainText();
    if (text.isEmpty()) {
        _statusBar->showMessage(QStringLiteral("编辑器为空，无需偏移"), 3000);
        return;
    }

    const auto offset = static_cast<qint64>(_offsetSpin->value());

    // 源项目在偏移期间禁用按钮，避免重复点击
    _offsetButton->setEnabled(false);
    _statusBar->showMessage(QStringLiteral("开始偏移时间（%1 ms）").arg(offset));

    auto work = text;
    for (const auto* key : {"dur", "begin", "end"}) {
        if (not tool::utils::offsetTtmlAttribute(work, QString::fromLatin1(key), offset)) {
            _offsetButton->setEnabled(true);
            _statusBar->showMessage(QStringLiteral("偏移 %1 失败：存在无法解析的时间码").arg(QString::fromLatin1(key)),
                                    5000);
            return;
        }
    }

    _editor->setPlainText(work);
    _offsetButton->setEnabled(true);
    _statusBar->showMessage(QStringLiteral("时间偏移完成（%1 ms）").arg(offset), 5000);
}

// ---------------------------------------------------------------------------
// 工具条：压缩
//   源项目 on_compressButton_clicked：记下滚动比例 → compressTtml →
//   失败弹框 → setPlainText → 按比例恢复滚动位置。
//   这里把弹框换成了状态栏提示（Ela 没有 QMessageBox 等价物）。
// ---------------------------------------------------------------------------
void MainWindow::onCompressTtml() {
    auto* scrollBar = _editor->verticalScrollBar();

    // 源项目直接 value()/maximum()，maximum 为 0 时会除零；这里先判一下
    const bool shouldRestoreScroll = scrollBar and scrollBar->isVisible() and scrollBar->maximum() > 0;
    double scrollRatio = 0.0;
    if (shouldRestoreScroll) {
        scrollRatio = static_cast<double>(scrollBar->value()) / scrollBar->maximum();
    }

    auto [ttml, status] = lyric::utils::compressTtml(_editor->toPlainText());
    if (status != lyric::utils::Status::Success) {
        _statusBar->showMessage(compressStatusText(status), 5000);
        return;
    }

    _editor->setPlainText(ttml);

    if (shouldRestoreScroll) {
        scrollBar->setValue(static_cast<int>(scrollRatio * scrollBar->maximum()));
    }

    _statusBar->showMessage(QStringLiteral("压缩完成"), 3000);
}

// ---------------------------------------------------------------------------
// 工具条：复制
//   源项目：QApplication::clipboard()->setText(ui->TTMLTextEdit->toPlainText());
// ---------------------------------------------------------------------------
void MainWindow::onCopyEditorText() {
    QApplication::clipboard()->setText(_editor->toPlainText());
    _statusBar->showMessage(QStringLiteral("已复制编辑器内容"), 3000);
}

void MainWindow::onPlaceholder(const QString& key) {
    qInfo().noquote() << "[stub]" << key;
    if (_statusBar) {
        _statusBar->showMessage(QStringLiteral("待实现：%1").arg(key), 3000);
    }
}

void MainWindow::onEditorTextChanged() {
    const auto text = _editor->toPlainText();

    if (_countLabel and not text.isEmpty()) {
        _countLabel->setText(QString::number(text.length()));
    }
    elif (_countLabel) { _countLabel->setText(QStringLiteral("0")); }

    // 文本一变就清解析缓存（源项目 on_TTMLTextEdit_textChanged 里的 _lyric.reset()）
    _lyric.reset();

    // 从 amll:meta 里提取歌名 / 歌手 / 专辑，拼成窗口标题。
    // 源项目用 indexOf 加硬编码偏移（34 / 32 / 30 就是前缀长度），
    // 这里改成按前缀实际长度算，避免硬编码数字对不上。
    const auto extractMeta = [&text](const QString& key) -> QString {
        const auto prefix = QStringLiteral("<amll:meta key=\"%1\" value=\"").arg(key);
        const auto begin = text.indexOf(prefix);
        if (begin == -1) {
            return {};
        }

        const auto valueBegin = begin + prefix.length();
        const auto end = text.indexOf(QLatin1Char('"'), valueBegin);
        if (end <= valueBegin) {
            return {};
        }

        return text.mid(valueBegin, end - valueBegin);
    };

    const auto musicName = extractMeta(QStringLiteral("musicName"));
    const auto artists = extractMeta(QStringLiteral("artists"));
    const auto album = extractMeta(QStringLiteral("album"));

    if (not musicName.isEmpty() and not artists.isEmpty() and not album.isEmpty()) {
        setWindowTitle(QStringLiteral("%1 - %2 - %3").arg(musicName, artists, album));
    } else {
        setWindowTitle(QStringLiteral("F-TTML-Tool"));
    }
}

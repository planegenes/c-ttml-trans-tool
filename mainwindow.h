#ifndef FTTMLTOOL_MAINWINDOW_H
#define FTTMLTOOL_MAINWINDOW_H

#include "ElaWindow.h"

#include <memory>
#include <optional>

class ElaMenu;
class ElaPlainTextEdit;
class ElaPushButton;
class ElaSpinBox;
class ElaStatusBar;
class ElaText;
class LyricObject;
class QAction;
class QDomNode;
class QWidget;

namespace tool::utils {
class OpenCCConverter;
}

class TtmlEditor;

// 迁移期主窗口骨架。
//
// 布局：
//   ┌───────────────────────────────────────┐
//   │ ElaWindow 标题栏（图标 / 标题 / 窗口按钮）│
//   ├───────────────────────────────────────┤
//   │ ElaMenuBar（唯一功能入口）              │
//   ├───────────────────────────────────────┤
//   │ 工具条：偏移 / 压缩 / 复制 / 字数        │
//   ├───────────────────────────────────────┤
//   │ ElaPlainTextEdit                       │
//   ├───────────────────────────────────────┤
//   │ ElaStatusBar                           │
//   └───────────────────────────────────────┘
//
// 功能全部通过菜单栏触发，所有动作目前落到 onPlaceholder() 占位。
// Ela 自带的侧边导航栏通过 setIsNavigationBarEnable(false) 关闭。
class MainWindow : public ElaWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow() override;

private:
    void initMenuBar();
    void initIpcServer();
    QWidget* createToolBar(QWidget* parent);
    void initEditor(QWidget* parent);
    void initStatusBar();

    // 占位动作
    QAction* addStub(ElaMenu* menu, const QString& text, const QString& key);
    // 已实现的动作（绑定到真实槽）
    QAction* addHandledAction(ElaMenu* menu, const QString& text, void (MainWindow::*slot)());
    void onPlaceholder(const QString& key);
    void onEditorTextChanged();

    // ---- 导入 ----
    void onImportFromLYS();
    void onImportFromQRC();
    void onImportFromYRC();
    void onImportFromKRC();
    void onImportFromFile();
    void onImportFromClipboard();
    void onImportFromUrl();

    // ---- 配置与小工具：不依赖 lyric，本阶段已完整迁移 ----
    void onConfigGithubId();
    void onConfigProxyMode();
    void onConfigProxyUrl();
    void onGenerateFilename();
    void onCopyDbCommand();
    void onCopyGitCommitCommand();

    // ---- 工具条：偏移 / 压缩 / 复制 ----
    void onApplyOffset();
    void onCompressTtml();
    void onCopyEditorText();

    bool ensureGithubId();
    QString makeDbRelativePath() const;

    // ---- 元数据（依赖 lyric 的 LyricObject）----
    void onCopyPresetMeta();
    void onCopyExtraMeta();
    void onCopySongWriter();
    void onQueryAnotherQid();
    void onResolveShareLink();

    // ---- 小工具（依赖 lyric）----
    void onToLineTrans();
    void onRemoveRuby();
    void onFormatTime();

    // ---- 复制为各种格式 ----
    void onCopyAsTTML();
    void onCopyAsAMLL();
    void onCopyAsASS();
    void onCopyAsLRC();
    void onCopyAsSPL();
    void onCopyAsLYS();
    void onCopyAsQRC();
    void onCopyAsYRC();
    void onCopyAsKRC();
    void onCopyAsTXT();

    // ---- 歌词编解码 ----
    void onDecodeKrc();
    void onEncodeKrc();

    // ---- 导出 ----
    void onExportTTML();
    void onExportAMLL();
    void onExportASS();
    void onExportLRC();
    void onExportSPL();
    void onExportLYS();
    void onExportYRC();
    void onExportKRC();
    void onExportTXT();
    void onExportQRC();

    // ---- 导出辅助 ----
    // 弹一个 Ela 风格的确认框（带遮罩），返回用户是否确认
    bool askConfirm(const QString& message, const QString& acceptText);
    // 写文件，失败时在状态栏报错
    bool writeTextFile(const QString& path, const QString& content);
    // 弹选路径对话框并写入，返回是否成功
    bool saveTextToFile(const QString& defaultFileName, const QString& filter, const QString& content);
    // 构造 LRC 的额外信息选项并让用户选；nullopt = 取消
    std::optional<QString> askLrcExtra();
    // 为 LYS / YRC 选副文件语言；nullopt = 取消，空串 = 不生成副文件
    std::optional<QString> askSubLanguage(const QString& title, const QStringList& langs);

    // ---- 繁简转换 ----
    void onToTraditional();
    void onToSimplified();

    // 把编辑器内容当作 XML 解析后，对一个转换器遍历所有文本节点并替换。
    // 返回 false 表示 XML 解析失败（此时编辑器内容不变）。
    bool convertTextNodes(const tool::utils::OpenCCConverter& converter);
    void convertScript(bool to_traditional);

    // 拖入 .ttml 文件
    void onTtmlFileDropped(const QString& filePath);

    // 解析当前编辑器内容，结果缓存到 _lyric；
    // 缓存会在编辑器 textChanged 时由 onEditorTextChanged() 清掉。
    bool parse();

    // 源项目在导入时都是 clear() + setPlainText()，这里统一包一下
    void setEditorText(const QString& text);

    TtmlEditor* _editor{nullptr};
    std::unique_ptr<tool::utils::OpenCCConverter> _t2sConverter;
    std::unique_ptr<tool::utils::OpenCCConverter> _s2tConverter;
    std::unique_ptr<LyricObject> _lyric;
    ElaSpinBox* _offsetSpin{nullptr};
    ElaPushButton* _offsetButton{nullptr};
    ElaPushButton* _compressButton{nullptr};
    ElaPushButton* _copyButton{nullptr};
    ElaText* _countLabel{nullptr};
    ElaStatusBar* _statusBar{nullptr};
};

#endif // FTTMLTOOL_MAINWINDOW_H

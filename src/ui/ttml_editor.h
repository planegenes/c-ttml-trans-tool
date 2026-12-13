#ifndef FTTMLTOOL_UI_TTML_EDITOR_H
#define FTTMLTOOL_UI_TTML_EDITOR_H

#include "ElaPlainTextEdit.h"

#include <QString>

class QDragEnterEvent;
class QDropEvent;

// 支持拖入 .ttml 文件的编辑器。
//
// 源项目的 MPlainTextEdit 重写了 dragEnterEvent / dropEvent：
//   - 只接受扩展名为 .ttml 的单个文件，其它一律 ignore()
//   - 拖入后读取文件内容塞进编辑器
// 这里改成发信号，由 MainWindow 统一处理（这样状态栏提示、缓存清理都能走同一条路径）。
class TtmlEditor : public ElaPlainTextEdit {
    Q_OBJECT
public:
    explicit TtmlEditor(QWidget* parent = nullptr);
    ~TtmlEditor() override;

Q_SIGNALS:
    // 用户把 .ttml 文件拖进来了，参数是本地文件路径
    void ttmlFileDropped(const QString& filePath);

protected:
    void dragEnterEvent(QDragEnterEvent* event) override;
    void dropEvent(QDropEvent* event) override;
};

#endif // FTTMLTOOL_UI_TTML_EDITOR_H

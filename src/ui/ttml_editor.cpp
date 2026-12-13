#include "ttml_editor.h"

#include <QDragEnterEvent>
#include <QDropEvent>
#include <QMimeData>
#include <QUrl>

namespace {
// 取出拖放数据里的第一个本地文件路径；不是本地文件或为空时返回空串
QString firstLocalFile(const QMimeData* mimeData) {
    if (mimeData == nullptr or not mimeData->hasUrls()) {
        return {};
    }

    const auto urls = mimeData->urls();
    if (urls.isEmpty()) {
        return {};
    }

    return urls.first().toLocalFile();
}

bool isTtmlFile(const QString& filePath) {
    return not filePath.isEmpty() and filePath.endsWith(QStringLiteral(".ttml"), Qt::CaseInsensitive);
}
} // namespace

TtmlEditor::TtmlEditor(QWidget* parent) : ElaPlainTextEdit(parent) { setAcceptDrops(true); }

TtmlEditor::~TtmlEditor() = default;

void TtmlEditor::dragEnterEvent(QDragEnterEvent* event) {
    // 与源项目一致：只接受 .ttml，其它类型直接拒绝，光标不会变成「可放下」
    if (isTtmlFile(firstLocalFile(event->mimeData()))) {
        event->acceptProposedAction();
    } else {
        event->ignore();
    }
}

void TtmlEditor::dropEvent(QDropEvent* event) {
    const auto filePath = firstLocalFile(event->mimeData());
    if (not isTtmlFile(filePath)) {
        event->ignore();
        return;
    }

    // 这里只负责把「拖进来了哪个文件」告诉外面，读文件由 MainWindow 做，
    // 便于统一走 setEditorText()（清缓存 + 更新字数 + 刷新标题）。
    event->acceptProposedAction();
    Q_EMIT ttmlFileDropped(filePath);
}

#ifndef FTTMLTOOL_UI_COPYABLE_ROWS_DIALOG_H
#define FTTMLTOOL_UI_COPYABLE_ROWS_DIALOG_H

#include "ElaDialog.h"

#include <QList>
#include <QPair>
#include <QString>
#include <QStringList>

class QVBoxLayout;

// 只读结果展示框：每一行是「标签：值 + 复制按钮」，可以单独复制某一项。
//
// 之所以不用 ElaLineEdit 直接显示：ElaLineEdit 继承 QLineEdit，是单行的，
// 塞多行文本会把换行吞掉，而且没法逐项复制。
class CopyableRowsDialog : public ElaDialog {
    Q_OBJECT
public:
    explicit CopyableRowsDialog(const QString& title, QWidget* parent = nullptr);
    ~CopyableRowsDialog() override;

    // 只读说明行，不带复制按钮（例如歌名）
    void addPlainRow(const QString& text);

    // 带复制按钮的一行
    void addCopyableRow(const QString& label, const QString& value);

    // 便捷入口
    static void show(QWidget* parent,
                     const QString& title,
                     const QStringList& plainRows,
                     const QList<QPair<QString, QString>>& copyableRows);

private:
    QVBoxLayout* _rowsLayout{nullptr};
    int _rowCount{0};
};

#endif // FTTMLTOOL_UI_COPYABLE_ROWS_DIALOG_H

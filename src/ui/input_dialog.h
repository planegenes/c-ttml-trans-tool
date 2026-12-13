#ifndef FTTMLTOOL_UI_INPUT_DIALOG_H
#define FTTMLTOOL_UI_INPUT_DIALOG_H

#include "ElaDialog.h"

class ElaLineEdit;
class ElaPushButton;
class QHBoxLayout;

// Ela 风格的单行文本输入框。
//
// 源项目用 QInputDialog::getText 设置 Github ID、输入 URL / QMID 并回显结果，
// Ela 没有对应组件，这里用 ElaDialog + ElaLineEdit + 若干 ElaPushButton 拼一个。
class InputDialog : public ElaDialog {
    Q_OBJECT
public:
    InputDialog(const QString& title, const QString& label, const QString& initial, QWidget* parent = nullptr);
    ~InputDialog() override;

    QString text() const;

    // 便捷入口：输入框，确定返回输入内容，取消返回空字符串
    static QString
    getText(QWidget* parent, const QString& title, const QString& label, const QString& initial = QString());

private:
    ElaLineEdit* _edit{nullptr};
    ElaPushButton* _okButton{nullptr};
    ElaPushButton* _cancelButton{nullptr};
    QHBoxLayout* _buttonLayout{nullptr};
};

#endif // FTTMLTOOL_UI_INPUT_DIALOG_H

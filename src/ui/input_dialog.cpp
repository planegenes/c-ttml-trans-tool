#include "input_dialog.h"

#include "ElaLineEdit.h"
#include "ElaPushButton.h"
#include "ElaText.h"

#include <QApplication>
#include <QClipboard>
#include <QHBoxLayout>
#include <QVBoxLayout>

InputDialog::InputDialog(const QString& title, const QString& label, const QString& initial, QWidget* parent)
    : ElaDialog(parent) {
    setWindowTitle(title);
    setFixedSize(500, 220);
    setIsFixedSize(true);
    setWindowModality(Qt::ApplicationModal);
    // 只需要关闭按钮，输入/结果框不需要最大化与置顶
    setWindowButtonFlags(ElaAppBarType::CloseButtonHint);

    auto* layout = new QVBoxLayout(this);
    // 顶部 52px 给 ElaDialog 自绘的标题栏让位（与官方 T_About 示例一致）
    layout->setContentsMargins(28, 52, 28, 24);
    layout->setSpacing(16);

    layout->addWidget(new ElaText(label, 14, this));

    _edit = new ElaLineEdit(this);
    _edit->setText(initial);
    _edit->setIsClearButtonEnable(true);
    layout->addWidget(_edit);

    layout->addStretch();

    _buttonLayout = new QHBoxLayout();
    _buttonLayout->setSpacing(12);
    _buttonLayout->addStretch();

    _cancelButton = new ElaPushButton(QStringLiteral("取消"), this);
    _okButton = new ElaPushButton(QStringLiteral("确定"), this);
    _okButton->setIsAccent(true);
    _buttonLayout->addWidget(_cancelButton);
    _buttonLayout->addWidget(_okButton);

    layout->addLayout(_buttonLayout);

    connect(_cancelButton, &ElaPushButton::clicked, this, &QDialog::reject);
    connect(_okButton, &ElaPushButton::clicked, this, &QDialog::accept);
    connect(_edit, &ElaLineEdit::returnPressed, this, &QDialog::accept);

    _edit->setFocus();
    _edit->selectAll();
}

InputDialog::~InputDialog() = default;

QString InputDialog::text() const { return _edit ? _edit->text() : QString(); }

QString InputDialog::getText(QWidget* parent, const QString& title, const QString& label, const QString& initial) {
    InputDialog dialog(title, label, initial, parent);
    dialog.moveToCenter();
    if (dialog.exec() == QDialog::Accepted) {
        return dialog.text().trimmed();
    }
    return {};
}

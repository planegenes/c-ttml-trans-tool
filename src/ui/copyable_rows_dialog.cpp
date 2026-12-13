#include "copyable_rows_dialog.h"

#include "ElaPushButton.h"
#include "ElaText.h"

#include <QApplication>
#include <QClipboard>
#include <QHBoxLayout>
#include <QVBoxLayout>

namespace {
constexpr int kRowHeight = 40;
constexpr int kBaseHeight = 190; // 标题栏留白 + 底部按钮
constexpr int kDialogWidth = 620;
} // namespace

CopyableRowsDialog::CopyableRowsDialog(const QString& title, QWidget* parent) : ElaDialog(parent) {
    setWindowTitle(title);
    setIsFixedSize(true);
    setWindowModality(Qt::ApplicationModal);
    setWindowButtonFlags(ElaAppBarType::CloseButtonHint);

    auto* layout = new QVBoxLayout(this);
    // 顶部 52px 留给 ElaDialog 自绘的标题栏
    layout->setContentsMargins(28, 52, 28, 24);
    layout->setSpacing(10);

    _rowsLayout = new QVBoxLayout();
    _rowsLayout->setContentsMargins(0, 0, 0, 0);
    _rowsLayout->setSpacing(8);
    layout->addLayout(_rowsLayout);

    layout->addStretch();

    auto* buttonLayout = new QHBoxLayout();
    buttonLayout->addStretch();
    auto* closeButton = new ElaPushButton(QStringLiteral("关闭"), this);
    closeButton->setIsAccent(true);
    buttonLayout->addWidget(closeButton);
    layout->addLayout(buttonLayout);

    connect(closeButton, &ElaPushButton::clicked, this, &QDialog::accept);

    setFixedSize(kDialogWidth, kBaseHeight);
}

CopyableRowsDialog::~CopyableRowsDialog() = default;

void CopyableRowsDialog::addPlainRow(const QString& text) {
    auto* label = new ElaText(text, 14, this);
    _rowsLayout->addWidget(label);

    ++_rowCount;
    setFixedHeight(kBaseHeight + _rowCount * kRowHeight);
}

void CopyableRowsDialog::addCopyableRow(const QString& label, const QString& value) {
    auto* row = new QWidget(this);
    auto* rowLayout = new QHBoxLayout(row);
    rowLayout->setContentsMargins(0, 0, 0, 0);
    rowLayout->setSpacing(12);

    auto* valueText = new ElaText(QStringLiteral("%1：%2").arg(label, value), 14, row);
    valueText->setTextInteractionFlags(Qt::TextSelectableByMouse);

    auto* copyButton = new ElaPushButton(QStringLiteral("复制"), row);
    copyButton->setFixedWidth(88);

    rowLayout->addWidget(valueText, 1);
    rowLayout->addWidget(copyButton);

    connect(copyButton, &ElaPushButton::clicked, row, [copyButton, value]() {
        QApplication::clipboard()->setText(value);
        copyButton->setText(QStringLiteral("已复制"));
    });

    _rowsLayout->addWidget(row);

    ++_rowCount;
    setFixedHeight(kBaseHeight + _rowCount * kRowHeight);
}

void CopyableRowsDialog::show(QWidget* parent,
                              const QString& title,
                              const QStringList& plainRows,
                              const QList<QPair<QString, QString>>& copyableRows) {
    CopyableRowsDialog dialog(title, parent);

    for (const auto& line : plainRows) {
        dialog.addPlainRow(line);
    }
    for (const auto& [label, value] : copyableRows) {
        dialog.addCopyableRow(label, value);
    }

    dialog.moveToCenter();
    dialog.exec();
}

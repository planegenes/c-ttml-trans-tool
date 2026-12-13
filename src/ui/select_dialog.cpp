#include "select_dialog.h"

#include "ElaComboBox.h"
#include "ElaPushButton.h"
#include "ElaText.h"

#include <QHBoxLayout>
#include <QVBoxLayout>

SelectDialog::SelectDialog(
    const QString& title, const QString& label, const QStringList& items, int currentIndex, QWidget* parent)
    : ElaDialog(parent) {
    setWindowTitle(title);
    setFixedSize(520, 230);
    setIsFixedSize(true);
    setWindowModality(Qt::ApplicationModal);
    setWindowButtonFlags(ElaAppBarType::CloseButtonHint);

    auto* layout = new QVBoxLayout(this);
    // 顶部 52px 留给 ElaDialog 自绘标题栏
    layout->setContentsMargins(28, 52, 28, 24);
    layout->setSpacing(16);

    layout->addWidget(new ElaText(label, 14, this));

    _combo = new ElaComboBox(this);
    _combo->addItems(items);
    if (currentIndex >= 0 and currentIndex < items.size()) {
        _combo->setCurrentIndex(currentIndex);
    }
    layout->addWidget(_combo);

    layout->addStretch();

    auto* buttonLayout = new QHBoxLayout();
    buttonLayout->setSpacing(12);
    buttonLayout->addStretch();

    auto* cancelButton = new ElaPushButton(QStringLiteral("取消"), this);
    auto* okButton = new ElaPushButton(QStringLiteral("确定"), this);
    okButton->setIsAccent(true);
    buttonLayout->addWidget(cancelButton);
    buttonLayout->addWidget(okButton);

    layout->addLayout(buttonLayout);

    connect(cancelButton, &ElaPushButton::clicked, this, &QDialog::reject);
    connect(okButton, &ElaPushButton::clicked, this, &QDialog::accept);
}

SelectDialog::~SelectDialog() = default;

int SelectDialog::selectedIndex() const { return _combo ? _combo->currentIndex() : -1; }

std::optional<QString> SelectDialog::getItem(
    QWidget* parent, const QString& title, const QString& label, const QStringList& items, int currentIndex) {
    if (items.isEmpty()) {
        return std::nullopt;
    }

    SelectDialog dialog(title, label, items, currentIndex, parent);
    dialog.moveToCenter();
    if (dialog.exec() != QDialog::Accepted) {
        return std::nullopt;
    }

    const auto index = dialog.selectedIndex();
    if (index < 0 or index >= items.size()) {
        return std::nullopt;
    }

    return items.at(index);
}

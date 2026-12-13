#include "lang_select_dialog.h"

#include "ElaComboBox.h"
#include "ElaPushButton.h"
#include "ElaText.h"

#include <QHBoxLayout>
#include <QVBoxLayout>

namespace {
// 「不导出」常驻每个下拉框的第一项
constexpr auto kSkipOption = "不导出";

// 一行「标签 + 下拉框」
QHBoxLayout* makeRow(QWidget* parent, const QString& label, const QStringList& items, ElaComboBox*& combo) {
    auto* row = new QHBoxLayout();
    row->setSpacing(12);

    auto* text = new ElaText(label, 14, parent);
    text->setFixedWidth(96);

    combo = new ElaComboBox(parent);
    combo->addItem(QString::fromUtf8(kSkipOption));

    if (items.isEmpty()) {
        // 没有可选语言时只剩「不导出」，下拉不可展开
        combo->setEnabled(false);
    } else {
        combo->addItems(items);
    }

    row->addWidget(text);
    row->addWidget(combo, 1);
    return row;
}
} // namespace

QString LangSelectDialog::skipOptionText() { return QString::fromUtf8(kSkipOption); }

LangSelectDialog::LangSelectDialog(QWidget* parent, const QStringList& transLangs, const QStringList& romaLangs)
    : ElaDialog(parent) {
    setWindowTitle(QStringLiteral("选择语言"));
    setFixedSize(520, 300);
    setIsFixedSize(true);
    setWindowModality(Qt::ApplicationModal);
    setWindowButtonFlags(ElaAppBarType::CloseButtonHint);

    auto* layout = new QVBoxLayout(this);
    // 顶部 52px 留给 ElaDialog 自绘标题栏
    layout->setContentsMargins(28, 52, 28, 24);
    layout->setSpacing(14);

    layout->addWidget(new ElaText(QStringLiteral("这份 TTML 里有多种翻译或音译，请选择要导出的语言："), 14, this));

    layout->addLayout(makeRow(this, QStringLiteral("翻译语言"), transLangs, _transCombo));
    layout->addLayout(makeRow(this, QStringLiteral("音译语言"), romaLangs, _romaCombo));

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

LangSelectDialog::~LangSelectDialog() = default;

QString LangSelectDialog::getTransLang() const {
    if (not _transCombo or not _transCombo->isEnabled()) {
        return {};
    }

    const auto text = _transCombo->currentText();
    return text == skipOptionText() ? QString() : text;
}

QString LangSelectDialog::getRomanLang() const {
    if (not _romaCombo or not _romaCombo->isEnabled()) {
        return {};
    }

    const auto text = _romaCombo->currentText();
    return text == skipOptionText() ? QString() : text;
}

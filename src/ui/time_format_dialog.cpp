#include "time_format_dialog.h"

#include "ElaComboBox.h"
#include "ElaPushButton.h"
#include "ElaText.h"

#include <QHBoxLayout>
#include <QVBoxLayout>

TimeFormatDialog::TimeFormatDialog(QWidget* parent) : ElaDialog(parent) {
    setWindowTitle(QStringLiteral("设置时间格式"));
    setFixedSize(460, 360);
    setIsFixedSize(true);
    setWindowModality(Qt::ApplicationModal);
    setWindowButtonFlags(ElaAppBarType::CloseButtonHint);

    auto* layout = new QVBoxLayout(this);
    // 顶部 52px 留给 ElaDialog 自绘标题栏
    layout->setContentsMargins(28, 52, 28, 24);
    layout->setSpacing(14);

    // 一行：「标签 + 下拉框」
    const auto makeRow = [this](const QString& label, const QStringList& items, ElaComboBox*& combo) {
        auto* row = new QHBoxLayout();
        row->setSpacing(12);

        auto* text = new ElaText(label, 14, this);
        text->setFixedWidth(88);

        combo = new ElaComboBox(this);
        combo->addItems(items);

        row->addWidget(text);
        row->addWidget(combo, 1);
        return row;
    };

    layout->addLayout(makeRow(QStringLiteral("前导"), {QStringLiteral("省略"), QStringLiteral("完整")}, _prefix));
    layout->addLayout(makeRow(QStringLiteral("精度"), {QStringLiteral("毫秒"), QStringLiteral("厘秒")}, _suffix));
    layout->addLayout(makeRow(QStringLiteral("分隔符"), {QStringLiteral("冒号"), QStringLiteral("点号")}, _symbol));

    _display = new ElaText(QString(), 20, this);
    layout->addWidget(_display);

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

    // 三个下拉框的取值映射与源项目 on_xxx_currentTextChanged 一致
    connect(_prefix, &ElaComboBox::currentTextChanged, this, [this](const QString& text) {
        toLong = (text == QStringLiteral("完整"));
        refreshDisplay();
    });
    connect(_suffix, &ElaComboBox::currentTextChanged, this, [this](const QString& text) {
        toCenti = (text == QStringLiteral("厘秒"));
        refreshDisplay();
    });
    connect(_symbol, &ElaComboBox::currentTextChanged, this, [this](const QString& text) {
        toDot = (text == QStringLiteral("点号"));
        refreshDisplay();
    });

    refreshDisplay();
}

TimeFormatDialog::~TimeFormatDialog() = default;

void TimeFormatDialog::refreshDisplay() {
    if (not _display) {
        return;
    }

    _display->setText(QStringLiteral("%1%2%3").arg(toLong ? QStringLiteral("00:00") : QStringLiteral("0"),
                                                   toDot ? QStringLiteral(".") : QStringLiteral(":"),
                                                   toCenti ? QStringLiteral("00") : QStringLiteral("000")));
}

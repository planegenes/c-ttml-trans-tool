#ifndef FTTMLTOOL_UI_TIME_FORMAT_DIALOG_H
#define FTTMLTOOL_UI_TIME_FORMAT_DIALOG_H

#include "ElaDialog.h"

class ElaComboBox;
class ElaText;

// 时间码格式化选项对话框，对应源项目 ttml-tool 的 TimeFormatDialog。
//
// 源项目用 .ui + connectSlotsByName，这里改成 Ela 组件代码构建：
//   QDialog          → ElaDialog
//   QComboBox ×3     → ElaComboBox ×3（前导 / 精度 / 分隔符）
//   QLabel display   → ElaText（预览）
//   QDialogButtonBox → 两个 ElaPushButton
class TimeFormatDialog : public ElaDialog {
    Q_OBJECT
public:
    explicit TimeFormatDialog(QWidget* parent = nullptr);
    ~TimeFormatDialog() override;

    // 三项与源项目同名同义，直接对应 LyricTime::toString(preLength, toCenti, toDot)
    bool toLong{false};  // 前导：省略 → false，完整 → true
    bool toCenti{false}; // 精度：毫秒 → false，厘秒 → true
    bool toDot{false};   // 分隔符：冒号 → false，点号 → true

private:
    void refreshDisplay();

    ElaComboBox* _prefix{nullptr};
    ElaComboBox* _suffix{nullptr};
    ElaComboBox* _symbol{nullptr};
    ElaText* _display{nullptr};
};

#endif // FTTMLTOOL_UI_TIME_FORMAT_DIALOG_H

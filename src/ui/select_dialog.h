#ifndef FTTMLTOOL_UI_SELECT_DIALOG_H
#define FTTMLTOOL_UI_SELECT_DIALOG_H

#include "ElaDialog.h"

#include <QString>
#include <QStringList>

#include <optional>

class ElaComboBox;
class ElaPushButton;
class ElaText;
class QHBoxLayout;

// Ela 风格的单选对话框，替代源项目的 QInputDialog::getItem。
//
// 目前用于「复制/导出为 LRC」时选择额外信息（无 / 音译 / 翻译），
// 以后 KRC 的 ts_lang / roma_lang 选择也可以复用它。
class SelectDialog : public ElaDialog {
    Q_OBJECT
public:
    SelectDialog(const QString& title,
                 const QString& label,
                 const QStringList& items,
                 int currentIndex,
                 QWidget* parent = nullptr);
    ~SelectDialog() override;

    [[nodiscard]] int selectedIndex() const;

    // 便捷入口：返回选中的文本；用户取消或列表为空时返回 std::nullopt
    static std::optional<QString> getItem(
        QWidget* parent, const QString& title, const QString& label, const QStringList& items, int currentIndex = 0);

private:
    ElaComboBox* _combo{nullptr};
};

#endif // FTTMLTOOL_UI_SELECT_DIALOG_H

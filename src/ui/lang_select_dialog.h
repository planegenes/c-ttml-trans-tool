#ifndef FTTMLTOOL_UI_LANG_SELECT_DIALOG_H
#define FTTMLTOOL_UI_LANG_SELECT_DIALOG_H

#include "ElaDialog.h"

#include <QString>
#include <QStringList>

class ElaComboBox;

// 选择翻译语言与音译语言的双下拉对话框。
//
// 源项目的 LangSelectDialog.ui 里有 7 个 QLabel、5 个 QComboBox、3 个 QListView，
// 但代码只用到其中的 tsComboBox 与 romaComboBox 两个，其余是遗留控件。
// 这里只保留真正在用的部分，并换成 Ela 组件。
//
// 与源项目的一个差异：每个下拉框的第一项固定为「不导出」，
// 选中时对应的 getTransLang() / getRomanLang() 返回空串，
// 于是 toQRC 那一段为空，对应文件就不会写出来。
class LangSelectDialog : public ElaDialog {
    Q_OBJECT
public:
    // 「不导出」选项的显示文案，供调用方比对
    static QString skipOptionText();

    LangSelectDialog(QWidget* parent, const QStringList& transLangs, const QStringList& romaLangs);
    ~LangSelectDialog() override;

    // 选中「不导出」时返回空串
    [[nodiscard]] QString getTransLang() const;
    [[nodiscard]] QString getRomanLang() const;

private:
    ElaComboBox* _transCombo{nullptr};
    ElaComboBox* _romaCombo{nullptr};
};

#endif // FTTMLTOOL_UI_LANG_SELECT_DIALOG_H

#pragma once

#include "core/SearchEngine.h"

#include <QWidget>

class QCheckBox;
class QLabel;
class QLineEdit;
class QToolButton;

namespace quillpad {

// 底部查找/替换条：查找、上/下、大小写/整词/正则、纯文本替换（可撤销）。
class FindBar : public QWidget
{
    Q_OBJECT

public:
    explicit FindBar(QWidget *parent = nullptr);

    SearchOptions options() const;
    QString replacement() const;
    QString searchText() const;

    void setStatusText(const QString &text);
    void setSearchText(const QString &text);
    void focusSearch();
    void focusReplace();
    bool searchHasFocus() const;

signals:
    void criteriaChanged();
    void findNext();
    void findPrevious();
    void replaceOne();
    void replaceAll();
    void closeRequested();

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    QLineEdit *m_searchEdit = nullptr;
    QLineEdit *m_replaceEdit = nullptr;
    QLabel *m_statusLabel = nullptr;
    QCheckBox *m_caseCheck = nullptr;
    QCheckBox *m_wholeWordCheck = nullptr;
    QCheckBox *m_regexCheck = nullptr;
    QToolButton *m_previousButton = nullptr;
    QToolButton *m_nextButton = nullptr;
    QToolButton *m_closeButton = nullptr;
};

} // namespace quillpad

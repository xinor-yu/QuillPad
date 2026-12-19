#pragma once

#include <QWidget>

class QLabel;

namespace quillpad {

// 状态栏：行/列 | 编码 | 换行 | 只读 | 字符数/选中数（满足必做 ②）。
class StatusBarWidget : public QWidget
{
    Q_OBJECT

public:
    explicit StatusBarWidget(QWidget *parent = nullptr);

    void setPosition(int line, int column);
    void setEncoding(const QString &text);
    void setEol(const QString &text, bool mixed);
    void setReadOnly(bool readOnly, const QString &reason = QString());
    void setStats(int characterCount, int selectedCount);
    void setExtraCursors(int count);
    void setSyntax(const QString &text);

private:
    QLabel *m_positionLabel = nullptr;
    QLabel *m_encodingLabel = nullptr;
    QLabel *m_eolLabel = nullptr;
    QLabel *m_readOnlyLabel = nullptr;
    QLabel *m_syntaxLabel = nullptr;
    QLabel *m_extraCursorLabel = nullptr;
    QLabel *m_statsLabel = nullptr;
};

} // namespace quillpad

#pragma once

#include <QObject>
#include <QRect>
#include <QVector>

class QKeyEvent;
class QTextCursor;

namespace quillpad {

class EditorWidget;

// 额外光标集合（只支持零长度插入点，不做多选区）。
// 编辑时通过 QTextCursor 跟踪位置，由文档自动调整偏移，避免"自下而上"手工补偿出错。
class MultiCursor : public QObject
{
    Q_OBJECT

public:
    explicit MultiCursor(EditorWidget *editor);

    int count() const { return m_positions.size(); }
    const QVector<int> &positions() const { return m_positions; }

    void addPosition(int position);
    void clear();

    bool handleKeyPress(QKeyEvent *event);
    QVector<QRect> cursorRects() const;

signals:
    void changed(int count);

private:
    void applyInsert(const QString &text);
    void applyBackspace();
    void applyDelete();
    void removeSelectionAt(QTextCursor &cursor, int length);
    QVector<int> allPositions() const;
    void finishEdit(const QVector<QTextCursor> &cursors, int mainIndex);

    EditorWidget *m_editor;
    QVector<int> m_positions;
};

} // namespace quillpad

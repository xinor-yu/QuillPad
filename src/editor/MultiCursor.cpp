#include "MultiCursor.h"

#include "EditorWidget.h"

#include <QKeyEvent>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>

#include <algorithm>

namespace quillpad {

MultiCursor::MultiCursor(EditorWidget *editor)
    : QObject(editor), m_editor(editor)
{
}

QVector<int> MultiCursor::allPositions() const
{
    QVector<int> positions = m_positions;
    const int mainPosition = m_editor->textCursor().position();
    positions.append(mainPosition);

    std::sort(positions.begin(), positions.end());
    positions.erase(std::unique(positions.begin(), positions.end()), positions.end());
    return positions;
}

void MultiCursor::addPosition(int position)
{
    if (position < 0 || position > m_editor->document()->characterCount() - 1)
        return;
    if (position == m_editor->textCursor().position())
        return;
    if (m_positions.contains(position))
        return;

    m_positions.append(position);
    std::sort(m_positions.begin(), m_positions.end());
    emit changed(m_positions.size());
    m_editor->viewport()->update();
}

void MultiCursor::clear()
{
    if (m_positions.isEmpty())
        return;
    m_positions.clear();
    emit changed(0);
    m_editor->viewport()->update();
}

void MultiCursor::finishEdit(const QVector<QTextCursor> &cursors, int mainIndex)
{
    if (mainIndex < 0 || mainIndex >= cursors.size())
        return;

    m_positions.clear();
    for (int i = 0; i < cursors.size(); ++i) {
        if (i != mainIndex)
            m_positions.append(cursors.at(i).position());
    }
    std::sort(m_positions.begin(), m_positions.end());

    m_editor->setTextCursor(cursors.at(mainIndex));
    emit changed(m_positions.size());
    m_editor->viewport()->update();
}

void MultiCursor::applyInsert(const QString &text)
{
    if (text.isEmpty())
        return;

    const QVector<int> positions = allPositions();
    const int mainPosition = m_editor->textCursor().position();

    QVector<QTextCursor> cursors;
    cursors.reserve(positions.size());
    int mainIndex = -1;
    for (int i = 0; i < positions.size(); ++i) {
        QTextCursor cursor(m_editor->document());
        cursor.setPosition(positions.at(i));
        cursors.append(cursor);
        if (positions.at(i) == mainPosition)
            mainIndex = i;
    }

    QTextCursor group(m_editor->document());
    group.beginEditBlock();
    for (int i = 0; i < cursors.size(); ++i)
        cursors[i].insertText(text);
    group.endEditBlock();

    finishEdit(cursors, mainIndex);
}

void MultiCursor::removeSelectionAt(QTextCursor &cursor, int length)
{
    const int start = qMax(0, cursor.position() - length);
    cursor.setPosition(start);
    cursor.setPosition(start + length, QTextCursor::KeepAnchor);
    cursor.removeSelectedText();
}

void MultiCursor::applyBackspace()
{
    const QVector<int> positions = allPositions();
    const int mainPosition = m_editor->textCursor().position();

    QVector<QTextCursor> cursors;
    cursors.reserve(positions.size());
    int mainIndex = -1;
    for (int i = 0; i < positions.size(); ++i) {
        QTextCursor cursor(m_editor->document());
        cursor.setPosition(positions.at(i));
        cursors.append(cursor);
        if (positions.at(i) == mainPosition)
            mainIndex = i;
    }

    QTextCursor group(m_editor->document());
    group.beginEditBlock();
    for (int i = cursors.size() - 1; i >= 0; --i) {
        QTextCursor &cursor = cursors[i];
        if (cursor.position() == 0)
            continue;
        cursor.setPosition(cursor.position() - 1);
        cursor.setPosition(cursor.position() + 1, QTextCursor::KeepAnchor);
        cursor.removeSelectedText();
    }
    group.endEditBlock();

    finishEdit(cursors, mainIndex);
}

void MultiCursor::applyDelete()
{
    const QVector<int> positions = allPositions();
    const int mainPosition = m_editor->textCursor().position();
    const int maxPosition = m_editor->document()->characterCount() - 1;

    QVector<QTextCursor> cursors;
    cursors.reserve(positions.size());
    int mainIndex = -1;
    for (int i = 0; i < positions.size(); ++i) {
        QTextCursor cursor(m_editor->document());
        cursor.setPosition(positions.at(i));
        cursors.append(cursor);
        if (positions.at(i) == mainPosition)
            mainIndex = i;
    }

    QTextCursor group(m_editor->document());
    group.beginEditBlock();
    for (int i = cursors.size() - 1; i >= 0; --i) {
        QTextCursor &cursor = cursors[i];
        if (cursor.position() >= maxPosition)
            continue;
        cursor.setPosition(cursor.position());
        cursor.setPosition(cursor.position() + 1, QTextCursor::KeepAnchor);
        cursor.removeSelectedText();
    }
    group.endEditBlock();

    finishEdit(cursors, mainIndex);
}

bool MultiCursor::handleKeyPress(QKeyEvent *event)
{
    if (m_positions.isEmpty())
        return false;

    switch (event->key()) {
    case Qt::Key_Escape:
        clear();
        return true;
    case Qt::Key_Backspace:
        applyBackspace();
        return true;
    case Qt::Key_Delete:
        applyDelete();
        return true;
    case Qt::Key_Return:
    case Qt::Key_Enter:
        applyInsert(QStringLiteral("\n"));
        return true;
    case Qt::Key_Tab:
        applyInsert(QStringLiteral("\t"));
        return true;
    default:
        break;
    }

    const QString text = event->text();
    const Qt::KeyboardModifiers modifiers = event->modifiers();
    if (!text.isEmpty()
        && !(modifiers & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier))) {
        applyInsert(text);
        return true;
    }
    return false;
}

QVector<QRect> MultiCursor::cursorRects() const
{
    QVector<QRect> rects;
    rects.reserve(m_positions.size());
    for (int position : m_positions) {
        QTextCursor cursor(m_editor->document());
        cursor.setPosition(position);
        const QRect rect = m_editor->cursorRect(cursor);
        if (rect.isValid() && rect.height() > 0)
            rects.append(rect);
    }
    return rects;
}

} // namespace quillpad

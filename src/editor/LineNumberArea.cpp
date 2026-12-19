#include "LineNumberArea.h"

#include "EditorWidget.h"

namespace quillpad {

LineNumberArea::LineNumberArea(EditorWidget *editor)
    : QWidget(editor), m_editor(editor)
{
    setCursor(Qt::ArrowCursor);
}

QSize LineNumberArea::sizeHint() const
{
    return QSize(m_editor->lineNumberAreaWidth(), 0);
}

void LineNumberArea::paintEvent(QPaintEvent *event)
{
    m_editor->lineNumberAreaPaintEvent(event);
}

} // namespace quillpad

#include "EditorWidget.h"

#include "LineNumberArea.h"
#include "MultiCursor.h"

#include <QFontMetrics>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPaintEvent>
#include <QScrollBar>
#include <QSyntaxHighlighter>
#include <QTextBlock>
#include <QTextDocument>
#include <QTextEdit>
#include <QWheelEvent>

namespace quillpad {

namespace {
constexpr int kMaxSearchHighlights = 5000;
}

EditorWidget::EditorWidget(QWidget *parent)
    : QPlainTextEdit(parent)
{
    setLineWrapMode(QPlainTextEdit::NoWrap);
    setWordWrapMode(QTextOption::NoWrap);
    setFrameShape(QFrame::NoFrame);
    setCenterOnScroll(true);
    setTabChangesFocus(false);
    setCursorWidth(2);

    QFont editorFont(QStringLiteral("Consolas"));
    editorFont.setPointSize(11);
    setFont(editorFont);
    setTabStopDistance(fontMetrics().horizontalAdvance(QLatin1Char(' ')) * 4);

    m_lineNumberArea = new LineNumberArea(this);
    m_multiCursor = new MultiCursor(this);

    connect(this, &QPlainTextEdit::cursorPositionChanged,
            this, &EditorWidget::onCursorPositionChanged);
    connect(this, &QPlainTextEdit::blockCountChanged,
            this, &EditorWidget::onBlockCountChanged);
    connect(this, &QPlainTextEdit::updateRequest,
            this, &EditorWidget::onUpdateRequest);
    connect(m_multiCursor, &MultiCursor::changed, this, [this](int count) {
        emit extraCursorCountChanged(count);
    });

    updateLineNumberAreaWidth();
    updateExtraSelections();
}

EditorWidget::~EditorWidget() = default;

void EditorWidget::setReadOnlyWithReason(const QString &reason)
{
    m_readOnlyReason = reason;
    m_forcedEditable = false;
    setReadOnly(!reason.isEmpty());
    if (!reason.isEmpty())
        clearExtraCursors();
    emit readOnlyReasonChanged(reason);
}

void EditorWidget::forceEditable()
{
    if (m_readOnlyReason.isEmpty())
        return;
    m_forcedEditable = true;
    m_readOnlyReason.clear();
    setReadOnly(false);
    if (m_largeFile) {
        // F9：强制编辑后仍关闭撤销与高亮，控制内存与卡顿。
        setUndoRedoEnabled(false);
        disableSyntax();
    }
    emit readOnlyReasonChanged(QString());
}

void EditorWidget::setLargeFileMode(bool enabled)
{
    m_largeFile = enabled;
    if (enabled) {
        setUndoRedoEnabled(false);
        disableSyntax();
        setWordWrapEnabled(false);
    }
}

void EditorWidget::applySyntaxForFile(const QString &filePath)
{
    m_filePath = filePath;
    m_syntaxKind = syntaxKindForFile(filePath);

    if (m_highlighter) {
        delete m_highlighter;
        m_highlighter = nullptr;
    }
    if (m_largeFile || m_syntaxKind == SyntaxKind::None)
        return;
    m_highlighter = createSyntaxHighlighter(m_syntaxKind, document(), SyntaxTheme::current());
}

void EditorWidget::disableSyntax()
{
    if (m_highlighter) {
        delete m_highlighter;
        m_highlighter = nullptr;
    }
    m_syntaxKind = SyntaxKind::None;
}

void EditorWidget::refreshTheme()
{
    if (m_highlighter) {
        delete m_highlighter;
        m_highlighter = nullptr;
    }
    if (!m_largeFile && m_syntaxKind != SyntaxKind::None) {
        m_syntaxKind = syntaxKindForFile(m_filePath);
        if (m_syntaxKind != SyntaxKind::None)
            m_highlighter = createSyntaxHighlighter(m_syntaxKind, document(), SyntaxTheme::current());
    }
    updateExtraSelections();
    m_lineNumberArea->update();
    viewport()->update();
}

void EditorWidget::setSearchHighlights(const QVector<SearchMatch> &matches, int currentIndex)
{
    m_searchMatches = matches;
    m_currentSearchIndex = currentIndex;
    updateExtraSelections();
}

void EditorWidget::setCurrentSearchIndex(int index)
{
    m_currentSearchIndex = index;
    if (m_searchMatches.isEmpty())
        return;
    updateExtraSelections();
    emit searchIndexChanged(index);
}

void EditorWidget::clearSearchHighlights()
{
    if (m_searchMatches.isEmpty())
        return;
    m_searchMatches.clear();
    m_currentSearchIndex = -1;
    updateExtraSelections();
}

int EditorWidget::highlightedSearchCount() const
{
    return qMin(m_searchMatches.size(), kMaxSearchHighlights);
}

void EditorWidget::setWordWrapEnabled(bool on)
{
    setLineWrapMode(on ? QPlainTextEdit::WidgetWidth : QPlainTextEdit::NoWrap);
    setWordWrapMode(on ? QTextOption::WrapAtWordBoundaryOrAnywhere : QTextOption::NoWrap);
    updateLineNumberAreaWidth();
}

bool EditorWidget::isWordWrapEnabled() const
{
    return lineWrapMode() != QPlainTextEdit::NoWrap;
}

void EditorWidget::setEditorFont(const QFont &font)
{
    setFont(font);
    setTabStopDistance(QFontMetrics(font).horizontalAdvance(QLatin1Char(' ')) * 4);
    updateLineNumberAreaWidth();
    m_lineNumberArea->update();
}

int EditorWidget::extraCursorCount() const
{
    return m_multiCursor->count();
}

void EditorWidget::addExtraCursorAbove()
{
    addExtraCursorVertically(-1);
}

void EditorWidget::addExtraCursorBelow()
{
    addExtraCursorVertically(1);
}

void EditorWidget::clearExtraCursors()
{
    m_multiCursor->clear();
}

void EditorWidget::addExtraCursorVertically(int direction)
{
    if (isReadOnly())
        return;

    int referencePosition = textCursor().position();
    if (m_multiCursor->count() > 0) {
        const QVector<int> &positions = m_multiCursor->positions();
        referencePosition = direction < 0 ? positions.first() : positions.last();
    }

    QTextCursor reference(document());
    reference.setPosition(referencePosition);
    const QTextBlock block = reference.block();
    const QTextBlock target = direction < 0 ? block.previous() : block.next();
    if (!target.isValid())
        return;

    const int column = reference.positionInBlock();
    const int maxColumn = qMax(0, target.length() - 1);
    const int targetPosition = target.position() + qMin(column, maxColumn);
    m_multiCursor->addPosition(targetPosition);
}

void EditorWidget::resizeEvent(QResizeEvent *event)
{
    QPlainTextEdit::resizeEvent(event);
    const QRect rect = contentsRect();
    m_lineNumberArea->setGeometry(
        QRect(rect.left(), rect.top(), lineNumberAreaWidth(), rect.height()));
}

void EditorWidget::paintEvent(QPaintEvent *event)
{
    QPlainTextEdit::paintEvent(event);

    if (m_multiCursor->count() <= 0)
        return;

    QPainter painter(viewport());
    const QColor caretColor = palette().color(QPalette::Text);
    for (const QRect &rect : m_multiCursor->cursorRects()) {
        painter.fillRect(QRect(rect.left(), rect.top(), 2, qMax(2, rect.height())), caretColor);
    }
}

void EditorWidget::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_Escape && m_multiCursor->count() > 0) {
        clearExtraCursors();
        return;
    }

    if (!isReadOnly() && !m_bulkAppending && m_multiCursor->count() > 0) {
        if (m_multiCursor->handleKeyPress(event))
            return;
    }

    QPlainTextEdit::keyPressEvent(event);
}

void EditorWidget::mousePressEvent(QMouseEvent *event)
{
    if (!isReadOnly() && event->button() == Qt::LeftButton
        && (event->modifiers() & Qt::AltModifier)) {
        const QTextCursor cursor = cursorForPosition(event->pos());
        m_multiCursor->addPosition(cursor.position());
        setFocus(Qt::MouseFocusReason);
        return;
    }
    QPlainTextEdit::mousePressEvent(event);
}

void EditorWidget::wheelEvent(QWheelEvent *event)
{
    if (event->modifiers() & Qt::ControlModifier) {
        emit zoomRequested(event->angleDelta().y());
        event->accept();
        return;
    }
    QPlainTextEdit::wheelEvent(event);
}

void EditorWidget::onCursorPositionChanged()
{
    const QTextCursor cursor = textCursor();
    emit cursorInfoChanged(cursor.blockNumber() + 1, cursor.positionInBlock() + 1);

    if (m_lineNumberArea)
        m_lineNumberArea->update();

    // 有搜索结果时不重建 5000 条 ExtraSelections，保证输入/移动光标不卡（P5）。
    if (m_searchMatches.isEmpty())
        updateCurrentLineSelectionOnly();
}

void EditorWidget::onBlockCountChanged(int newBlockCount)
{
    Q_UNUSED(newBlockCount);
    updateLineNumberAreaWidth();
}

void EditorWidget::onUpdateRequest(const QRect &rect, int dy)
{
    if (dy != 0)
        m_lineNumberArea->scroll(0, dy);
    else
        m_lineNumberArea->update(0, rect.y(), m_lineNumberArea->width(), rect.height());

    if (rect.contains(viewport()->rect()))
        updateLineNumberAreaWidth();
}

void EditorWidget::updateLineNumberAreaWidth()
{
    const int width = lineNumberAreaWidth();
    // 分块加载时 blockCount 每批都变；宽度只在位数变化时才需要重设，
    // 避免每次 append 都触发 viewport 边距重排（100 MB 打开的关键优化）。
    if (width == m_cachedLineNumberWidth)
        return;
    m_cachedLineNumberWidth = width;
    setViewportMargins(width, 0, 0, 0);
    if (m_lineNumberArea) {
        // 位数变化（如 999 → 1000 行）时立即调整行号栏宽度，避免裁剪/错位。
        const QRect rect = contentsRect();
        m_lineNumberArea->setGeometry(rect.left(), rect.top(), width, rect.height());
    }
}

int EditorWidget::lineNumberAreaWidth() const
{
    int digits = 1;
    int max = qMax(1, blockCount());
    while (max >= 10) {
        max /= 10;
        ++digits;
    }
    const int padding = 14;
    return padding + fontMetrics().horizontalAdvance(QLatin1Char('9')) * qMax(digits, 2);
}

void EditorWidget::updateCurrentLineSelectionOnly()
{
    QList<QTextEdit::ExtraSelection> selections;
    selections.append(currentLineSelection());
    setExtraSelections(selections);
}

QTextEdit::ExtraSelection EditorWidget::currentLineSelection() const
{
    QTextEdit::ExtraSelection selection;
    selection.format.setBackground(SyntaxTheme::current().currentLine);
    selection.format.setProperty(QTextFormat::FullWidthSelection, true);
    selection.cursor = textCursor();
    selection.cursor.clearSelection();
    return selection;
}

void EditorWidget::updateExtraSelections()
{
    QList<QTextEdit::ExtraSelection> selections;

    if (m_searchMatches.isEmpty()) {
        selections.append(currentLineSelection());
        setExtraSelections(selections);
        return;
    }

    const SyntaxPalette &palette = SyntaxTheme::current();
    const int count = qMin(m_searchMatches.size(), kMaxSearchHighlights);
    selections.reserve(count);
    for (int i = 0; i < count; ++i) {
        const SearchMatch &match = m_searchMatches.at(i);
        QTextEdit::ExtraSelection selection;
        selection.cursor = QTextCursor(document());
        selection.cursor.setPosition(match.position);
        selection.cursor.setPosition(match.position + match.length, QTextCursor::KeepAnchor);
        selection.format.setBackground(i == m_currentSearchIndex ? palette.searchCurrent
                                                                 : palette.searchMatch);
        selections.append(selection);
    }
    setExtraSelections(selections);
}

void EditorWidget::lineNumberAreaPaintEvent(QPaintEvent *event)
{
    QPainter painter(m_lineNumberArea);
    const SyntaxPalette &palette = SyntaxTheme::current();
    painter.fillRect(event->rect(), palette.gutterBackground);

    QTextBlock block = firstVisibleBlock();
    int blockNumber = block.blockNumber();
    int top = qRound(blockBoundingGeometry(block).translated(contentOffset()).top());
    int bottom = top + qRound(blockBoundingRect(block).height());
    const int currentBlock = textCursor().blockNumber();
    const int lineHeight = fontMetrics().height();

    while (block.isValid() && top <= event->rect().bottom()) {
        if (block.isVisible() && bottom >= event->rect().top()) {
            const bool current = (blockNumber == currentBlock);
            painter.setPen(current ? palette.gutterCurrent : palette.gutterText);
            painter.setFont(font());
            painter.drawText(0, top, m_lineNumberArea->width() - 6, lineHeight,
                             Qt::AlignRight | Qt::AlignTop, QString::number(blockNumber + 1));
        }
        block = block.next();
        top = bottom;
        bottom = top + qRound(blockBoundingRect(block).height());
        ++blockNumber;
    }
}

void EditorWidget::beginBulkAppend()
{
    m_bulkAppending = true;
    setReadOnly(true);
    setUndoRedoEnabled(false);
    disableSyntax();
    setWordWrapEnabled(false);
    clear();
    m_searchMatches.clear();
    m_currentSearchIndex = -1;
}

void EditorWidget::appendTextChunk(const QString &chunk)
{
    if (chunk.isEmpty())
        return;
    // 直接定位到文档末尾位置（O(1)），避免 movePosition(End) 在百万行文档上
    // 逐块扫描，导致 100 MB 分块加载退化为 O(n²)。
    QTextCursor cursor(document());
    cursor.setPosition(qMax(0, document()->characterCount() - 1));
    cursor.insertText(chunk);
}

void EditorWidget::endBulkAppend()
{
    m_bulkAppending = false;
    document()->setModified(false);
    document()->clearUndoRedoStacks();
    QTextCursor cursor(document());
    cursor.movePosition(QTextCursor::Start);
    setTextCursor(cursor);
    verticalScrollBar()->setValue(0);
}

} // namespace quillpad

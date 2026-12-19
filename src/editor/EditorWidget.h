#pragma once

#include "SyntaxTheme.h"
#include "core/SearchEngine.h"

#include <QPlainTextEdit>
#include <QVector>

class QSyntaxHighlighter;

namespace quillpad {

class LineNumberArea;
class MultiCursor;

// 编辑器内核：行号栏、当前行、搜索高亮、多光标、只读拦截、大文件分块加载。
// 所有装饰都走 ExtraSelections，不修改文档格式。
class EditorWidget : public QPlainTextEdit
{
    Q_OBJECT

public:
    explicit EditorWidget(QWidget *parent = nullptr);
    ~EditorWidget() override;

    // 只读模式（二进制 / 编码未知 / 大文件 / 文件只读）
    void setReadOnlyWithReason(const QString &reason);
    QString readOnlyReason() const { return m_readOnlyReason; }
    bool isForcedEditable() const { return m_forcedEditable; }
    void forceEditable();   // F9：大文件「仍然尝试编辑」逃生按钮

    void setLargeFileMode(bool enabled);
    bool isLargeFileMode() const { return m_largeFile; }

    // 语法高亮（JSON / Markdown / C++）
    void applySyntaxForFile(const QString &filePath);
    void disableSyntax();
    void refreshTheme();

    // 搜索高亮：只高亮前 5000 处（F10），计数由 MainWindow 负责。
    void setSearchHighlights(const QVector<SearchMatch> &matches, int currentIndex);
    void setCurrentSearchIndex(int index);
    void clearSearchHighlights();
    int highlightedSearchCount() const;

    void setWordWrapEnabled(bool on);
    bool isWordWrapEnabled() const;

    void setEditorFont(const QFont &font);

    int extraCursorCount() const;
    void addExtraCursorAbove();
    void addExtraCursorBelow();
    void clearExtraCursors();

    int lineNumberAreaWidth() const;
    void lineNumberAreaPaintEvent(QPaintEvent *event);

    // 大文件分块加载：1 MB / 批，期间 UI 保持可响应。
    void beginBulkAppend();
    void appendTextChunk(const QString &chunk);
    void endBulkAppend();

signals:
    void cursorInfoChanged(int line, int column);
    void extraCursorCountChanged(int count);
    void readOnlyReasonChanged(const QString &reason);
    void zoomRequested(int delta);
    void searchIndexChanged(int index);

protected:
    void resizeEvent(QResizeEvent *event) override;
    void paintEvent(QPaintEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;

private slots:
    void onCursorPositionChanged();
    void onBlockCountChanged(int newBlockCount);
    void onUpdateRequest(const QRect &rect, int dy);

private:
    void updateLineNumberAreaWidth();
    void updateExtraSelections();
    void updateCurrentLineSelectionOnly();
    void addExtraCursorVertically(int direction);
    QTextEdit::ExtraSelection currentLineSelection() const;

    LineNumberArea *m_lineNumberArea = nullptr;
    MultiCursor *m_multiCursor = nullptr;
    QSyntaxHighlighter *m_highlighter = nullptr;

    SyntaxKind m_syntaxKind = SyntaxKind::None;
    QString m_filePath;

    QVector<SearchMatch> m_searchMatches;
    int m_currentSearchIndex = -1;

    QString m_readOnlyReason;
    bool m_largeFile = false;
    bool m_forcedEditable = false;
    bool m_bulkAppending = false;
    int m_cachedLineNumberWidth = -1;
};

} // namespace quillpad

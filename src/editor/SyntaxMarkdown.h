#pragma once

#include "SyntaxTheme.h"

#include <QRegularExpression>
#include <QSyntaxHighlighter>
#include <QTextCharFormat>

namespace quillpad {

class SyntaxMarkdown : public QSyntaxHighlighter
{
    Q_OBJECT

public:
    SyntaxMarkdown(QTextDocument *document, const SyntaxPalette &palette);

    void setPalette(const SyntaxPalette &palette);

protected:
    void highlightBlock(const QString &text) override;

private:
    void rebuildFormats();
    void applyInline(const QString &text);

    SyntaxPalette m_palette;
    QTextCharFormat m_headingFormat;
    QTextCharFormat m_boldFormat;
    QTextCharFormat m_italicFormat;
    QTextCharFormat m_codeFormat;
    QTextCharFormat m_linkFormat;
    QTextCharFormat m_quoteFormat;
    QTextCharFormat m_listFormat;
    QTextCharFormat m_ruleFormat;

    QRegularExpression m_headingRegex;
    QRegularExpression m_boldRegex;
    QRegularExpression m_italicRegex;
    QRegularExpression m_strikeRegex;
    QRegularExpression m_codeRegex;
    QRegularExpression m_linkRegex;
    QRegularExpression m_quoteRegex;
    QRegularExpression m_listRegex;
    QRegularExpression m_ruleRegex;
    QRegularExpression m_fenceRegex;
};

} // namespace quillpad

#pragma once

#include "SyntaxTheme.h"

#include <QRegularExpression>
#include <QSyntaxHighlighter>
#include <QTextCharFormat>
#include <QVector>

namespace quillpad {

class SyntaxJson : public QSyntaxHighlighter
{
    Q_OBJECT

public:
    SyntaxJson(QTextDocument *document, const SyntaxPalette &palette);

    void setPalette(const SyntaxPalette &palette);

protected:
    void highlightBlock(const QString &text) override;

private:
    void rebuildFormats();
    void apply(const QRegularExpression &regex, const QTextCharFormat &format, const QString &text,
               bool protectStrings);

    SyntaxPalette m_palette;
    QTextCharFormat m_stringFormat;
    QTextCharFormat m_numberFormat;
    QTextCharFormat m_literalFormat;
    QTextCharFormat m_punctuationFormat;

    QRegularExpression m_stringRegex;
    QRegularExpression m_numberRegex;
    QRegularExpression m_literalRegex;
    QRegularExpression m_punctuationRegex;
};

} // namespace quillpad

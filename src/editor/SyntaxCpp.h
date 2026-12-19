#pragma once

#include "SyntaxTheme.h"

#include <QRegularExpression>
#include <QSyntaxHighlighter>
#include <QSet>
#include <QTextCharFormat>

namespace quillpad {

class SyntaxCpp : public QSyntaxHighlighter
{
    Q_OBJECT

public:
    SyntaxCpp(QTextDocument *document, const SyntaxPalette &palette);

    void setPalette(const SyntaxPalette &palette);

protected:
    void highlightBlock(const QString &text) override;

private:
    void rebuildFormats();
    void applyCommentsAndStrings(const QString &text);
    void applyKeywordsAndNumbers(const QString &text);

    SyntaxPalette m_palette;
    QTextCharFormat m_keywordFormat;
    QTextCharFormat m_typeFormat;
    QTextCharFormat m_stringFormat;
    QTextCharFormat m_commentFormat;
    QTextCharFormat m_numberFormat;
    QTextCharFormat m_preprocessorFormat;

    QSet<QString> m_keywords;
    QRegularExpression m_stringRegex;
    QRegularExpression m_charRegex;
    QRegularExpression m_numberRegex;
    QRegularExpression m_typeRegex;
    QRegularExpression m_preprocessorRegex;
};

} // namespace quillpad

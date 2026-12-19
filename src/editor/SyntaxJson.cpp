#include "SyntaxJson.h"

#include <QVector>

namespace quillpad {

SyntaxJson::SyntaxJson(QTextDocument *document, const SyntaxPalette &palette)
    : QSyntaxHighlighter(document), m_palette(palette)
{
    m_stringRegex = QRegularExpression(QStringLiteral("\"(?:\\\\.|[^\"\\\\])*\""));
    m_numberRegex = QRegularExpression(QStringLiteral("\\b-?(?:0|[1-9]\\d*)(?:\\.\\d+)?(?:[eE][+-]?\\d+)?\\b"));
    m_literalRegex = QRegularExpression(QStringLiteral("\\b(?:true|false|null)\\b"));
    m_punctuationRegex = QRegularExpression(QStringLiteral("[{}\\[\\],:]"));
    rebuildFormats();
}

void SyntaxJson::setPalette(const SyntaxPalette &palette)
{
    m_palette = palette;
    rebuildFormats();
    rehighlight();
}

void SyntaxJson::rebuildFormats()
{
    m_stringFormat = QTextCharFormat();
    m_stringFormat.setForeground(m_palette.string);

    m_numberFormat = QTextCharFormat();
    m_numberFormat.setForeground(m_palette.number);

    m_literalFormat = QTextCharFormat();
    m_literalFormat.setForeground(m_palette.keyword);
    m_literalFormat.setFontWeight(QFont::Bold);

    m_punctuationFormat = QTextCharFormat();
    m_punctuationFormat.setForeground(m_palette.punctuation);
}

void SyntaxJson::apply(const QRegularExpression &regex, const QTextCharFormat &format,
                       const QString &text, bool protectStrings)
{
    QRegularExpressionMatchIterator it = regex.globalMatch(text);
    while (it.hasNext()) {
        const QRegularExpressionMatch match = it.next();
        int start = match.capturedStart(0);
        int length = match.capturedLength(0);
        if (start < 0 || length <= 0)
            continue;

        if (protectStrings) {
            // 避免给字符串内部的数字/标点着色：字符串范围由调用方先着色，
            // 这里用简单扫描判断是否落在引号内。
            int quotes = 0;
            for (int i = 0; i < start; ++i) {
                if (text.at(i) == QLatin1Char('"') && (i == 0 || text.at(i - 1) != QLatin1Char('\\')))
                    ++quotes;
            }
            if (quotes % 2 == 1)
                continue;
        }
        setFormat(start, length, format);
    }
}

void SyntaxJson::highlightBlock(const QString &text)
{
    // 先给字符串之外的语法着色，最后用字符串格式覆盖，避免字符串内部被误染。
    apply(m_punctuationRegex, m_punctuationFormat, text, true);
    apply(m_numberRegex, m_numberFormat, text, true);
    apply(m_literalRegex, m_literalFormat, text, true);
    apply(m_stringRegex, m_stringFormat, text, false);
}

} // namespace quillpad

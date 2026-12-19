#include "SyntaxMarkdown.h"

namespace quillpad {

namespace {
constexpr int kFenceState = 2;
}

SyntaxMarkdown::SyntaxMarkdown(QTextDocument *document, const SyntaxPalette &palette)
    : QSyntaxHighlighter(document), m_palette(palette)
{
    m_headingRegex = QRegularExpression(QStringLiteral("^#{1,6}\\s.*$"));
    m_boldRegex = QRegularExpression(QStringLiteral("\\*\\*[^*\\n]+\\*\\*|__[^_\\n]+__"));
    m_italicRegex = QRegularExpression(QStringLiteral("(?<!\\*)\\*[^*\\n]+\\*(?!\\*)|(?<!_)_[^_\\n]+_(?!_)"));
    m_strikeRegex = QRegularExpression(QStringLiteral("~~[^~\\n]+~~"));
    m_codeRegex = QRegularExpression(QStringLiteral("`[^`\\n]+`"));
    m_linkRegex = QRegularExpression(QStringLiteral("\\[[^\\]\\n]*\\]\\([^)\\n]*\\)"));
    m_quoteRegex = QRegularExpression(QStringLiteral("^\\s*>.*$"));
    m_listRegex = QRegularExpression(QStringLiteral("^(\\s*)([-*+]|\\d+[.)])\\s"));
    m_ruleRegex = QRegularExpression(QStringLiteral("^\\s*(?:-{3,}|\\*{3,}|_{3,})\\s*$"));
    m_fenceRegex = QRegularExpression(QStringLiteral("^\\s*```"));
    rebuildFormats();
}

void SyntaxMarkdown::setPalette(const SyntaxPalette &palette)
{
    m_palette = palette;
    rebuildFormats();
    rehighlight();
}

void SyntaxMarkdown::rebuildFormats()
{
    m_headingFormat = QTextCharFormat();
    m_headingFormat.setForeground(m_palette.heading);
    m_headingFormat.setFontWeight(QFont::Bold);

    m_boldFormat = QTextCharFormat();
    m_boldFormat.setForeground(m_palette.text);
    m_boldFormat.setFontWeight(QFont::Bold);

    m_italicFormat = QTextCharFormat();
    m_italicFormat.setForeground(m_palette.emphasis);
    m_italicFormat.setFontItalic(true);

    m_codeFormat = QTextCharFormat();
    m_codeFormat.setForeground(m_palette.codeSpan);
    m_codeFormat.setBackground(m_palette.currentLine);

    m_linkFormat = QTextCharFormat();
    m_linkFormat.setForeground(m_palette.link);
    m_linkFormat.setFontUnderline(true);

    m_quoteFormat = QTextCharFormat();
    m_quoteFormat.setForeground(m_palette.quoteMarker);
    m_quoteFormat.setFontItalic(true);

    m_listFormat = QTextCharFormat();
    m_listFormat.setForeground(m_palette.listMarker);

    m_ruleFormat = QTextCharFormat();
    m_ruleFormat.setForeground(m_palette.quoteMarker);
}

void SyntaxMarkdown::applyInline(const QString &text)
{
    // 引用、列表标记先着色，正文规则再覆盖。
    QRegularExpressionMatch quote = m_quoteRegex.match(text);
    if (quote.hasMatch())
        setFormat(quote.capturedStart(0), quote.capturedLength(0), m_quoteFormat);

    QRegularExpressionMatch list = m_listRegex.match(text);
    if (list.hasMatch())
        setFormat(list.capturedStart(2), list.capturedLength(2), m_listFormat);

    QRegularExpressionMatch rule = m_ruleRegex.match(text);
    if (rule.hasMatch())
        setFormat(rule.capturedStart(0), rule.capturedLength(0), m_ruleFormat);

    auto applyAll = [&](const QRegularExpression &regex, const QTextCharFormat &format) {
        QRegularExpressionMatchIterator it = regex.globalMatch(text);
        while (it.hasNext()) {
            const QRegularExpressionMatch m = it.next();
            setFormat(m.capturedStart(0), m.capturedLength(0), format);
        }
    };

    applyAll(m_italicRegex, m_italicFormat);
    applyAll(m_boldRegex, m_boldFormat);
    applyAll(m_strikeRegex, m_italicFormat);
    applyAll(m_linkRegex, m_linkFormat);
    // 行内代码最后覆盖，保护其中的 * _ 等字符
    applyAll(m_codeRegex, m_codeFormat);
}

void SyntaxMarkdown::highlightBlock(const QString &text)
{
    setCurrentBlockState(0);

    const bool wasInFence = (previousBlockState() == kFenceState);
    QRegularExpressionMatch fence = m_fenceRegex.match(text);

    if (wasInFence) {
        const int closeIndex = text.indexOf(QLatin1String("```"));
        if (closeIndex >= 0) {
            setFormat(0, closeIndex + 3, m_codeFormat);
            setCurrentBlockState(0);
            // 关闭围栏之后的内容按普通 Markdown 处理
            if (closeIndex + 3 < text.length())
                applyInline(text.mid(closeIndex + 3));
        } else {
            setFormat(0, text.length(), m_codeFormat);
            setCurrentBlockState(kFenceState);
        }
        return;
    }

    if (fence.hasMatch()) {
        const int start = fence.capturedStart(0);
        const int languageEnd = text.indexOf(QLatin1String("```"), start + 3);
        // 单行 ```lang``` 视为行内围栏
        if (languageEnd >= 0) {
            setFormat(start, text.length() - start, m_codeFormat);
        } else {
            setFormat(start, text.length() - start, m_codeFormat);
            setCurrentBlockState(kFenceState);
        }
        return;
    }

    QRegularExpressionMatch heading = m_headingRegex.match(text);
    if (heading.hasMatch()) {
        setFormat(heading.capturedStart(0), heading.capturedLength(0), m_headingFormat);
        return;
    }

    applyInline(text);
}

} // namespace quillpad

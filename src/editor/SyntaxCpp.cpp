#include "SyntaxCpp.h"

namespace quillpad {

SyntaxCpp::SyntaxCpp(QTextDocument *document, const SyntaxPalette &palette)
    : QSyntaxHighlighter(document), m_palette(palette)
{
    m_keywords = {
        QStringLiteral("class"), QStringLiteral("struct"), QStringLiteral("union"),
        QStringLiteral("enum"), QStringLiteral("namespace"), QStringLiteral("using"),
        QStringLiteral("template"), QStringLiteral("typename"), QStringLiteral("public"),
        QStringLiteral("private"), QStringLiteral("protected"), QStringLiteral("virtual"),
        QStringLiteral("override"), QStringLiteral("final"), QStringLiteral("static"),
        QStringLiteral("const"), QStringLiteral("constexpr"), QStringLiteral("consteval"),
        QStringLiteral("return"), QStringLiteral("if"), QStringLiteral("else"),
        QStringLiteral("for"), QStringLiteral("while"), QStringLiteral("do"),
        QStringLiteral("switch"), QStringLiteral("case"), QStringLiteral("default"),
        QStringLiteral("break"), QStringLiteral("continue"), QStringLiteral("new"),
        QStringLiteral("delete"), QStringLiteral("this"), QStringLiteral("nullptr"),
        QStringLiteral("true"), QStringLiteral("false"), QStringLiteral("auto"),
        QStringLiteral("extern"), QStringLiteral("inline"), QStringLiteral("volatile"),
        QStringLiteral("mutable"), QStringLiteral("friend"), QStringLiteral("operator"),
        QStringLiteral("sizeof"), QStringLiteral("try"), QStringLiteral("catch"),
        QStringLiteral("throw"), QStringLiteral("noexcept"), QStringLiteral("static_cast"),
        QStringLiteral("dynamic_cast"), QStringLiteral("const_cast"),
        QStringLiteral("reinterpret_cast"), QStringLiteral("co_await"),
        QStringLiteral("co_return"), QStringLiteral("co_yield"), QStringLiteral("concept"),
        QStringLiteral("requires"), QStringLiteral("decltype"), QStringLiteral("void"),
        QStringLiteral("bool"), QStringLiteral("char"), QStringLiteral("int"),
        QStringLiteral("float"), QStringLiteral("double"), QStringLiteral("long"),
        QStringLiteral("short"), QStringLiteral("signed"), QStringLiteral("unsigned"),
        QStringLiteral("wchar_t"), QStringLiteral("char8_t"), QStringLiteral("char16_t"),
        QStringLiteral("char32_t")
    };

    m_stringRegex = QRegularExpression(QStringLiteral("\"(?:\\\\.|[^\"\\\\])*\""));
    m_charRegex = QRegularExpression(QStringLiteral("'(?:\\\\.|[^'\\\\])*'"));
    m_numberRegex = QRegularExpression(
        QStringLiteral("\\b(?:0[xX][0-9a-fA-F]+|0[bB][01]+|\\d+(?:\\.\\d+)?(?:[eE][+-]?\\d+)?)[uUlLfF]*\\b"));
    m_typeRegex = QRegularExpression(QStringLiteral("\\b[A-Z][A-Za-z0-9_]*\\b"));
    m_preprocessorRegex = QRegularExpression(QStringLiteral("^\\s*#.*$"));

    rebuildFormats();
}

void SyntaxCpp::setPalette(const SyntaxPalette &palette)
{
    m_palette = palette;
    rebuildFormats();
    rehighlight();
}

void SyntaxCpp::rebuildFormats()
{
    m_keywordFormat = QTextCharFormat();
    m_keywordFormat.setForeground(m_palette.keyword);
    m_keywordFormat.setFontWeight(QFont::DemiBold);

    m_typeFormat = QTextCharFormat();
    m_typeFormat.setForeground(m_palette.type);

    m_stringFormat = QTextCharFormat();
    m_stringFormat.setForeground(m_palette.string);

    m_commentFormat = QTextCharFormat();
    m_commentFormat.setForeground(m_palette.comment);
    m_commentFormat.setFontItalic(true);

    m_numberFormat = QTextCharFormat();
    m_numberFormat.setForeground(m_palette.number);

    m_preprocessorFormat = QTextCharFormat();
    m_preprocessorFormat.setForeground(m_palette.preprocessor);
}

void SyntaxCpp::applyKeywordsAndNumbers(const QString &text)
{
    // 关键字：按单词边界匹配，避免误染标识符。
    const QStringList words = text.split(QRegularExpression(QStringLiteral("\\b")));
    Q_UNUSED(words);

    QRegularExpressionMatchIterator it =
        QRegularExpression(QStringLiteral("\\b[A-Za-z_]\\w*\\b")).globalMatch(text);
    while (it.hasNext()) {
        const QRegularExpressionMatch match = it.next();
        const QString word = match.captured(0);
        if (m_keywords.contains(word))
            setFormat(match.capturedStart(0), match.capturedLength(0), m_keywordFormat);
    }

    QRegularExpressionMatchIterator typeIt = m_typeRegex.globalMatch(text);
    while (typeIt.hasNext()) {
        const QRegularExpressionMatch match = typeIt.next();
        if (!m_keywords.contains(match.captured(0)))
            setFormat(match.capturedStart(0), match.capturedLength(0), m_typeFormat);
    }

    QRegularExpressionMatchIterator numberIt = m_numberRegex.globalMatch(text);
    while (numberIt.hasNext()) {
        const QRegularExpressionMatch match = numberIt.next();
        setFormat(match.capturedStart(0), match.capturedLength(0), m_numberFormat);
    }

    QRegularExpressionMatchIterator stringIt = m_stringRegex.globalMatch(text);
    while (stringIt.hasNext()) {
        const QRegularExpressionMatch match = stringIt.next();
        setFormat(match.capturedStart(0), match.capturedLength(0), m_stringFormat);
    }

    QRegularExpressionMatchIterator charIt = m_charRegex.globalMatch(text);
    while (charIt.hasNext()) {
        const QRegularExpressionMatch match = charIt.next();
        setFormat(match.capturedStart(0), match.capturedLength(0), m_stringFormat);
    }
}

void SyntaxCpp::applyCommentsAndStrings(const QString &text)
{
    // 单行注释
    const int lineComment = text.indexOf(QLatin1String("//"));
    if (lineComment >= 0)
        setFormat(lineComment, text.length() - lineComment, m_commentFormat);

    // 预处理指令
    if (text.trimmed().startsWith(QLatin1Char('#'))) {
        const QRegularExpressionMatch match = m_preprocessorRegex.match(text);
        if (match.hasMatch())
            setFormat(match.capturedStart(0), match.capturedLength(0), m_preprocessorFormat);
    }

    // 多行注释（支持跨块状态）
    setCurrentBlockState(0);
    int startIndex = 0;
    if (previousBlockState() != 1)
        startIndex = text.indexOf(QLatin1String("/*"));

    while (startIndex >= 0) {
        const int endIndex = text.indexOf(QLatin1String("*/"), startIndex + 2);
        int commentLength = 0;
        if (endIndex == -1) {
            setCurrentBlockState(1);
            commentLength = text.length() - startIndex;
        } else {
            commentLength = endIndex - startIndex + 2;
        }
        setFormat(startIndex, commentLength, m_commentFormat);
        startIndex = (endIndex == -1) ? -1 : text.indexOf(QLatin1String("/*"), startIndex + commentLength);
    }
}

void SyntaxCpp::highlightBlock(const QString &text)
{
    applyKeywordsAndNumbers(text);
    applyCommentsAndStrings(text);
}

} // namespace quillpad

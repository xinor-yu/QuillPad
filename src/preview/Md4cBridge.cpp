#include "Md4cBridge.h"

#include <QRegularExpression>

extern "C" {
#include "md4c-html.h"
}

namespace quillpad {

namespace {

void appendOutput(const MD_CHAR *text, MD_SIZE size, void *userdata)
{
    auto *buffer = static_cast<QByteArray *>(userdata);
    buffer->append(text, static_cast<int>(size));
}

// md4c-html 输出的任务列表是 <input type=checkbox>，QTextBrowser 不渲染表单控件，
// 转成 Unicode 方框（D3 的 ☐/☑ 方案）。
QString convertTaskLists(const QString &html)
{
    static const QRegularExpression inputRegex(
        QStringLiteral("<input[^>]*type=\"checkbox\"[^>]*>"),
        QRegularExpression::CaseInsensitiveOption);

    QString result;
    result.reserve(html.size());
    int last = 0;
    QRegularExpressionMatchIterator it = inputRegex.globalMatch(html);
    while (it.hasNext()) {
        const QRegularExpressionMatch match = it.next();
        result += html.mid(last, match.capturedStart(0) - last);
        const QString tag = match.captured(0);
        result += tag.contains(QLatin1String("checked"), Qt::CaseInsensitive)
                      ? QStringLiteral("☑ ")
                      : QStringLiteral("☐ ");
        last = match.capturedEnd(0);
    }
    result += html.mid(last);
    return result;
}

// md4c-html 对 ~~text~~ 输出 <del>（见 third_party/md4c/md4c-html.c）；
// Qt 5.15 富文本不支持 <del>，官方支持的是 <s>。代码块/行内代码里的
// "<del>" 已被 md4c 转义成 &lt;del&gt;，因此这里不会误替换。
QString convertStrikethrough(const QString &html)
{
    QString result = html;
    result.replace(QStringLiteral("<del>"), QStringLiteral("<s>"));
    result.replace(QStringLiteral("</del>"), QStringLiteral("</s>"));
    return result;
}

// 预览整体缩放：所有字号都从同一基准 pt 按百分比等比缩放（50%–300%）。
QString scaledPt(int basePt, int zoomPercent)
{
    const int zoom = qBound(50, zoomPercent, 300);
    return QString::number(qMax(1, qRound(basePt * zoom / 100.0))) + QLatin1String("pt");
}

// Qt 5.15 对 <h1>…<h6> 的布局字号由文档默认字体推导，CSS/字符格式里的 font-size
// 不参与布局（实测：h1 的字符格式已从 20pt 改到 40pt，行高仍不变），因此缩放时
// 标题会"不跟队"。这里把标题改写成带内联 font-size 的 <p>：内联字号对 <p> 生效
// （实测 20pt→40pt 行高 52→106px），标题即可与正文一起等比缩放。
QString styleHeadings(const QString &bodyHtml, int zoomPercent, bool dark)
{
    static const QRegularExpression headingRegex(
        QStringLiteral("<h([1-6])>(.*?)</h[1-6]>"),
        QRegularExpression::DotMatchesEverythingOption);
    const QString headingColor = dark ? QStringLiteral("#D4D4D4") : QStringLiteral("#1F2328");

    QString result;
    result.reserve(bodyHtml.size() + 64);
    int last = 0;
    QRegularExpressionMatchIterator it = headingRegex.globalMatch(bodyHtml);
    while (it.hasNext()) {
        const QRegularExpressionMatch match = it.next();
        result += bodyHtml.mid(last, match.capturedStart(0) - last);

        const int level = match.captured(1).toInt();
        int basePt = 12;
        if (level == 1)
            basePt = 20;
        else if (level == 2)
            basePt = 17;
        else if (level == 3)
            basePt = 14;

        // color 也内联写死：标题不再是 h 标签后，引用块内的标题会继承 blockquote
        // 的灰色；补上主题标题色可保持与改造前一致。
        result += QStringLiteral(
                      "<p style=\"font-size: %1; font-weight: bold; color: %2;"
                      " margin: 18px 0 8px 0;\">")
                      .arg(scaledPt(basePt, zoomPercent), headingColor);
        result += match.captured(2);
        result += QLatin1String("</p>");
        last = match.capturedEnd(0);
    }
    result += bodyHtml.mid(last);
    return result;
}

// ---------------------------------------------------------------- 脚注原位
// md4c 把所有被引用的脚注定义收集到文档末尾统一输出
// （<section class="footnotes">，见 md4c.c 的 md_process_footnote_defs）。
// 用户预期是"定义之后的正文显示在脚注下方"，因此这里在第一个顶层脚注定义
// 之前插入一个唯一占位段落，渲染后把文末 section 整块搬到占位段落处；
// 找不到安全插入点时原样返回（回落到标准文末行为，内容不丢）。
struct FootnotePlacement
{
    QString markdown;
    QString marker;
};

bool isFenceOpener(const QString &line, QChar *fenceChar, int *fenceLen)
{
    int i = 0;
    while (i < line.size() && line.at(i) == QLatin1Char(' '))
        ++i;
    if (i > 3 || line.size() - i < 3)   // 围栏最多 3 空格缩进 + 至少 3 个字符
        return false;
    const QChar c = line.at(i);
    if (c != QLatin1Char('`') && c != QLatin1Char('~'))
        return false;
    int len = 0;
    while (i + len < line.size() && line.at(i + len) == c)
        ++len;
    if (len < 3)
        return false;
    *fenceChar = c;
    *fenceLen = len;
    return true;
}

bool isFenceCloser(const QString &line, QChar fenceChar, int fenceLen)
{
    int i = 0;
    while (i < line.size() && line.at(i) == QLatin1Char(' '))
        ++i;
    if (i > 3)
        return false;
    int len = 0;
    while (i + len < line.size() && line.at(i + len) == fenceChar)
        ++len;
    if (len < fenceLen || len < 3)
        return false;
    for (int k = i + len; k < line.size(); ++k) {
        if (!line.at(k).isSpace())
            return false;
    }
    return true;
}

FootnotePlacement injectFootnoteMarker(const QString &markdown)
{
    FootnotePlacement out{markdown, QString()};
    if (!markdown.contains(QLatin1String("[^")))
        return out;   // 快路径：没有脚注语法

    QString marker = QStringLiteral("quillpadfnmark7c1e4b");
    while (markdown.contains(marker))
        marker += QLatin1Char('X');   // 避免与用户内容冲突

    static const QRegularExpression defRx(
        QStringLiteral("^\\[\\^[^\\[\\]\\s]{1,75}\\]:"));
    bool inFence = false;
    QChar fenceChar;
    int fenceLen = 0;
    bool prevBlank = true;
    int i = 0;
    while (i <= markdown.size()) {
        int lineEnd = markdown.indexOf(QLatin1Char('\n'), i);
        if (lineEnd < 0)
            lineEnd = markdown.size();
        QString line = markdown.mid(i, lineEnd - i);
        line.remove(QLatin1Char('\r'));

        // 围栏跟踪：按 CommonMark，围栏代码块可以打断段落（开栏不要求前一行为空），
        // 同字符且长度不短于开栏才关栏。漏判会导致把围栏内的 [^x]: 误当脚注定义。
        if (!inFence && isFenceOpener(line, &fenceChar, &fenceLen))
            inFence = true;
        else if (inFence && isFenceCloser(line, fenceChar, fenceLen))
            inFence = false;

        // 定义判定：行首 0 缩进 + 块首（前一行为空 / 文档首）+ 不在围栏内。
        // 依据：md4c 只从块首消费 [^label]: 定义（md4c.c 的
        // md_consume_link_reference_definitions）。
        if (!inFence && prevBlank && !line.isEmpty() && defRx.match(line).hasMatch()) {
            out.markdown.insert(i, marker + QLatin1String("\n\n"));
            out.marker = marker;
            return out;
        }
        prevBlank = line.trimmed().isEmpty();
        i = lineEnd + 1;
    }
    return out;
}

QString relocateFootnoteSection(const QString &html, const QString &marker)
{
    if (marker.isEmpty())
        return html;

    const QString markerParagraph = QStringLiteral("<p>%1</p>").arg(marker);
    QString result = html;
    const int markerPos = result.indexOf(markerParagraph);
    const int sectionBegin = result.lastIndexOf(QStringLiteral("<section class=\"footnotes\">"));
    if (markerPos >= 0 && sectionBegin > markerPos) {
        const int sectionEnd = result.indexOf(QStringLiteral("</section>"), sectionBegin);
        if (sectionEnd >= 0) {
            constexpr int kSectionCloseLen = 10;   // strlen("</section>")
            const int after = sectionEnd + kSectionCloseLen;
            const QString section = result.mid(sectionBegin, after - sectionBegin);
            result.remove(sectionBegin, after - sectionBegin);
            // section 在 marker 之后被移除，markerPos 仍然有效。
            result.replace(markerPos, markerParagraph.size(),
                           QStringLiteral("<hr>\n") + section + QLatin1Char('\n'));
        }
    }
    if (result.contains(markerParagraph))
        result.remove(markerParagraph);
    result.remove(marker);   // 兜底：占位 token 绝不外泄
    return result;
}

// 原始 md4c 渲染（未做后处理），供"注入失败回退"复用。
QString renderRawHtml(const QString &markdown)
{
    const QByteArray utf8 = markdown.toUtf8();
    QByteArray html;
    html.reserve(utf8.size() * 2);

    const unsigned parserFlags = MD_FLAG_TABLES | MD_FLAG_TASKLISTS | MD_FLAG_STRIKETHROUGH
            | MD_FLAG_FOOTNOTES | MD_FLAG_NOHTML | MD_FLAG_PERMISSIVEAUTOLINKS;
    const int result = md_html(utf8.constData(), static_cast<MD_SIZE>(utf8.size()),
                               appendOutput, &html, parserFlags, 0);
    if (result != 0)
        return QStringLiteral("<p><em>Markdown 渲染失败（md4c error %1）。</em></p>").arg(result);
    return QString::fromUtf8(html);
}

QString postProcessHtml(const QString &rawHtml)
{
    return convertStrikethrough(convertTaskLists(rawHtml));
}

} // namespace

QString Md4cBridge::toHtml(const QString &markdown)
{
    const FootnotePlacement placement = injectFootnoteMarker(markdown);
    QString body = postProcessHtml(renderRawHtml(placement.markdown));
    if (placement.marker.isEmpty())
        return body;

    const QString markerParagraph = QStringLiteral("<p>%1</p>").arg(placement.marker);
    if (!body.contains(markerParagraph)) {
        // 占位段落没有出现在正文（例如插入点落在代码块等异常路径）：回退到
        // 不注入占位符的原始渲染，宁可脚注留在文末，也不能污染正文。
        return postProcessHtml(renderRawHtml(markdown));
    }
    return relocateFootnoteSection(body, placement.marker);
}

QString Md4cBridge::cssForTheme(bool dark, int zoomPercent)
{
    const QString text = dark ? QStringLiteral("#D4D4D4") : QStringLiteral("#1F2328");
    const QString border = dark ? QStringLiteral("#3C3C3C") : QStringLiteral("#D0D7DE");
    const QString codeBg = dark ? QStringLiteral("#2B2B2B") : QStringLiteral("#F6F8FA");
    const QString link = dark ? QStringLiteral("#4FC1FF") : QStringLiteral("#0969DA");
    const QString quote = dark ? QStringLiteral("#B0B0B0") : QStringLiteral("#57606A");
    const QString codeText = dark ? QStringLiteral("#CE9178") : QStringLiteral("#A31515");

    // 所有字号都显式写 font-size：100% 时与旧版继承值一致，
    // 缩放时 body/h1–h6/p/li/td/th/code/pre 一起等比变化。
    const QString bodyPt = scaledPt(11, zoomPercent);
    const QString h1Pt = scaledPt(20, zoomPercent);
    const QString h2Pt = scaledPt(17, zoomPercent);
    const QString h3Pt = scaledPt(14, zoomPercent);
    const QString h456Pt = scaledPt(12, zoomPercent);

    QString css;
    css.reserve(1600);
    css += QStringLiteral(
               "body { color: %1; font-family: 'Microsoft YaHei UI','Segoe UI',sans-serif;"
               " font-size: %2; line-height: 150%; margin: 8px 16px 24px 16px; }\n")
               .arg(text, bodyPt);
    css += QStringLiteral("h1,h2,h3,h4,h5,h6 { color: %1; margin: 18px 0 8px 0; }\n").arg(text);
    css += QStringLiteral("h1 { font-size: %1; } h2 { font-size: %2; } h3 { font-size: %3; }\n")
               .arg(h1Pt, h2Pt, h3Pt);
    css += QStringLiteral("h4,h5,h6 { font-size: %1; }\n").arg(h456Pt);
    css += QStringLiteral("p { font-size: %1; margin: 6px 0; }\n").arg(bodyPt);
    css += QStringLiteral("a { color: %1; text-decoration: none; }\n").arg(link);
    css += QStringLiteral(
               "code { font-family: Consolas,'Cascadia Mono',monospace; background-color: %1;"
               " color: %2; font-size: %3; padding: 0 3px; }\n")
               .arg(codeBg, codeText, bodyPt);
    css += QStringLiteral(
               "pre { font-family: Consolas,'Cascadia Mono',monospace; background-color: %1;"
               " font-size: %2; padding: 8px 10px; margin: 0; white-space: pre-wrap;"
               " line-height: 115%; }\n")
               .arg(codeBg, bodyPt);
    css += QStringLiteral(
               "pre code { background-color: transparent; padding: 0; font-size: %1;"
               " line-height: 115%; }\n")
               .arg(bodyPt);
    css += QStringLiteral(
               "blockquote { color: %1; margin: 8px 0 8px 4px; padding-left: 10px;"
               " border-left: 3px solid %2; }\n")
               .arg(quote, border);
    css += QStringLiteral("ul, ol { margin: 4px 0 4px 18px; }\n");
    css += QStringLiteral("li { font-size: %1; margin: 2px 0; }\n").arg(bodyPt);
    css += QStringLiteral("table { border-collapse: collapse; margin: 8px 0; }\n");
    css += QStringLiteral("th, td { border: 1px solid %1; padding: 4px 8px; font-size: %2; }\n")
               .arg(border, bodyPt);
    css += QStringLiteral("th { background-color: %1; }\n").arg(codeBg);
    css += QStringLiteral("hr { border: none; border-top: 1px solid %1; margin: 14px 0; }\n")
               .arg(border);
    css += QStringLiteral("img { max-width: 100%; }\n");
    return css;
}

QString Md4cBridge::wrapDocument(const QString &bodyHtml, bool dark, int zoomPercent)
{
    const QString background = dark ? QStringLiteral("#1E1E1E") : QStringLiteral("#FFFFFF");
    // 标题在 Qt 里不吃字号 CSS，必须先改写成带内联字号的 <p> 才能跟随缩放。
    const QString styledBody = styleHeadings(bodyHtml, zoomPercent, dark);
    return QStringLiteral(
               "<html><head><meta charset=\"utf-8\"><style>%1"
               "body { background-color: %2; }"
               "</style></head><body>%3</body></html>")
        .arg(cssForTheme(dark, zoomPercent), background, styledBody);
}

} // namespace quillpad

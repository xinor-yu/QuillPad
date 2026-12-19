#include "SyntaxTheme.h"

#include "SyntaxCpp.h"
#include "SyntaxJson.h"
#include "SyntaxMarkdown.h"

#include "../util/PathUtils.h"

#include <QTextDocument>

namespace quillpad {

namespace {
SyntaxPalette g_palette = SyntaxPalette::light();
}

SyntaxPalette SyntaxPalette::light()
{
    SyntaxPalette p;
    p.isDark = false;
    p.background = QColor(0xFD, 0xFD, 0xFD);
    p.text = QColor(0x1F, 0x23, 0x28);
    p.keyword = QColor(0xAF, 0x00, 0xDB);
    p.type = QColor(0x26, 0x7F, 0x99);
    p.string = QColor(0xA3, 0x15, 0x15);
    p.comment = QColor(0x00, 0x80, 0x00);
    p.number = QColor(0x09, 0x86, 0x58);
    p.preprocessor = QColor(0x80, 0x80, 0x00);
    p.function = QColor(0x79, 0x5E, 0x26);
    p.punctuation = QColor(0x38, 0x3A, 0x3D);

    p.heading = QColor(0x05, 0x50, 0xAE);
    p.emphasis = QColor(0x95, 0x38, 0x00);
    p.codeSpan = QColor(0xA3, 0x15, 0x15);
    p.link = QColor(0x09, 0x69, 0xDA);
    p.listMarker = QColor(0xCF, 0x22, 0x2E);
    p.quoteMarker = QColor(0x6E, 0x77, 0x81);

    p.currentLine = QColor(0xED, 0xF3, 0xFA);
    p.searchMatch = QColor(0xFF, 0xF2, 0x9C);
    p.searchCurrent = QColor(0xFF, 0xB6, 0x2B);

    p.gutterText = QColor(0x8C, 0x95, 0x9F);
    p.gutterBackground = QColor(0xF3, 0xF4, 0xF6);
    p.gutterCurrent = QColor(0x1F, 0x23, 0x28);

    p.readOnlyBanner = QColor(0xFF, 0xF4, 0xCE);
    return p;
}

SyntaxPalette SyntaxPalette::dark()
{
    SyntaxPalette p;
    p.isDark = true;
    p.background = QColor(0x1E, 0x1E, 0x1E);
    p.text = QColor(0xD4, 0xD4, 0xD4);
    p.keyword = QColor(0xC5, 0x86, 0xC0);
    p.type = QColor(0x4E, 0xC9, 0xB0);
    p.string = QColor(0xCE, 0x91, 0x78);
    p.comment = QColor(0x6A, 0x99, 0x55);
    p.number = QColor(0xB5, 0xCE, 0xA8);
    p.preprocessor = QColor(0xDC, 0xDC, 0xAA);
    p.function = QColor(0xDC, 0xDC, 0xAA);
    p.punctuation = QColor(0xD4, 0xD4, 0xD4);

    p.heading = QColor(0x56, 0x9C, 0xD6);
    p.emphasis = QColor(0xD7, 0xBA, 0x7D);
    p.codeSpan = QColor(0xCE, 0x91, 0x78);
    p.link = QColor(0x4F, 0xC1, 0xFF);
    p.listMarker = QColor(0xE0, 0x6C, 0x75);
    p.quoteMarker = QColor(0x9C, 0xDC, 0xFE);

    p.currentLine = QColor(0x2A, 0x2D, 0x2E);
    p.searchMatch = QColor(0x5A, 0x50, 0x1E);
    p.searchCurrent = QColor(0x8A, 0x6D, 0x00);

    p.gutterText = QColor(0x85, 0x85, 0x85);
    p.gutterBackground = QColor(0x25, 0x25, 0x26);
    p.gutterCurrent = QColor(0xE8, 0xE8, 0xE8);

    p.readOnlyBanner = QColor(0x5A, 0x4A, 0x1E);
    return p;
}

const SyntaxPalette &SyntaxTheme::current()
{
    return g_palette;
}

void SyntaxTheme::setCurrent(const SyntaxPalette &palette)
{
    g_palette = palette;
}

SyntaxKind syntaxKindForFile(const QString &path)
{
    const QString kind = util::syntaxKindForFile(path);
    if (kind == QLatin1String("json"))
        return SyntaxKind::Json;
    if (kind == QLatin1String("cpp"))
        return SyntaxKind::Cpp;
    if (kind == QLatin1String("markdown"))
        return SyntaxKind::Markdown;
    return SyntaxKind::None;
}

QString syntaxKindName(SyntaxKind kind)
{
    switch (kind) {
    case SyntaxKind::Json:     return QStringLiteral("JSON");
    case SyntaxKind::Cpp:      return QStringLiteral("C++");
    case SyntaxKind::Markdown: return QStringLiteral("Markdown");
    case SyntaxKind::None:     break;
    }
    return QStringLiteral("纯文本");
}

QSyntaxHighlighter *createSyntaxHighlighter(SyntaxKind kind, QTextDocument *document,
                                            const SyntaxPalette &palette)
{
    switch (kind) {
    case SyntaxKind::Json:
        return new SyntaxJson(document, palette);
    case SyntaxKind::Cpp:
        return new SyntaxCpp(document, palette);
    case SyntaxKind::Markdown:
        return new SyntaxMarkdown(document, palette);
    case SyntaxKind::None:
        break;
    }
    return nullptr;
}

} // namespace quillpad

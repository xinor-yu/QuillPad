#pragma once

#include <QColor>
#include <QString>

class QSyntaxHighlighter;
class QTextDocument;

namespace quillpad {

enum class SyntaxKind {
    None = 0,
    Json,
    Cpp,
    Markdown
};

struct SyntaxPalette {
    bool isDark = false;

    QColor background;
    QColor text;
    QColor keyword;
    QColor type;
    QColor string;
    QColor comment;
    QColor number;
    QColor preprocessor;
    QColor function;
    QColor punctuation;

    QColor heading;
    QColor emphasis;
    QColor codeSpan;
    QColor link;
    QColor listMarker;
    QColor quoteMarker;

    QColor currentLine;
    QColor searchMatch;
    QColor searchCurrent;

    QColor gutterText;
    QColor gutterBackground;
    QColor gutterCurrent;

    QColor readOnlyBanner;

    static SyntaxPalette light();
    static SyntaxPalette dark();
};

// 全局当前配色：ThemeManager 切换主题时更新；编辑器/高亮器读取后即时生效。
class SyntaxTheme
{
public:
    static const SyntaxPalette &current();
    static void setCurrent(const SyntaxPalette &palette);
};

SyntaxKind syntaxKindForFile(const QString &path);
QString syntaxKindName(SyntaxKind kind);

QSyntaxHighlighter *createSyntaxHighlighter(SyntaxKind kind, QTextDocument *document,
                                            const SyntaxPalette &palette);

} // namespace quillpad

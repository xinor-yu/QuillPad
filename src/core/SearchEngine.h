#pragma once

#include <QRegularExpression>
#include <QString>
#include <QVector>

namespace quillpad {

struct SearchOptions {
    QString query;
    bool caseSensitive = false;
    bool wholeWord = false;
    bool regex = false;
    int maxMatches = 200000;   // 保护上限：超出后 truncated=true
};

struct SearchMatch {
    int position = 0;
    int length = 0;
    int end() const { return position + length; }
};

struct SearchResult {
    QVector<SearchMatch> matches;
    int totalCount = 0;
    bool truncated = false;
    QString error;

    bool isEmpty() const { return matches.isEmpty(); }
    // 高亮只取前 limit 处（F10：>5000 只高亮前 5000）。
    QVector<SearchMatch> highlighted(int limit = 5000) const;
};

// 纯函数查找：输入（快照文本 + 参数）→ 输出（命中位置 + 总数）。
// 不依赖 UI，可在线程池执行；计数与高亮解耦。
class SearchEngine {
public:
    static SearchResult findAll(const QString &haystack, const SearchOptions &options);
    static QRegularExpression buildRegex(const SearchOptions &options);

    // 在命中集合里找下一个/上一个（支持循环）。找不到返回 -1。
    static int nextMatchIndex(const QVector<SearchMatch> &matches, int cursorPosition, bool forward, bool wrap);
    static int matchIndexAt(const QVector<SearchMatch> &matches, int cursorPosition);

    static bool isWordChar(QChar c);
};

} // namespace quillpad

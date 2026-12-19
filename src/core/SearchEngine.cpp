#include "SearchEngine.h"

namespace quillpad {

namespace {
bool isWholeWordAt(const QString &haystack, int position, int length)
{
    if (position > 0 && SearchEngine::isWordChar(haystack.at(position - 1)))
        return false;
    const int after = position + length;
    if (after < haystack.size() && SearchEngine::isWordChar(haystack.at(after)))
        return false;
    return true;
}
} // namespace

QVector<SearchMatch> SearchResult::highlighted(int limit) const
{
    if (limit <= 0 || matches.size() <= limit)
        return matches;
    return matches.mid(0, limit);
}

bool SearchEngine::isWordChar(QChar c)
{
    return c.isLetterOrNumber() || c == QLatin1Char('_');
}

QRegularExpression SearchEngine::buildRegex(const SearchOptions &options)
{
    QString pattern = options.query;
    if (options.wholeWord) {
        // 单字符宽度的前后视断言，兼容 CJK（\b 在中文语境下不可靠）。
        pattern = QStringLiteral("(?<![\\p{L}\\p{N}_])(?:%1)(?![\\p{L}\\p{N}_])").arg(pattern);
    }

    QRegularExpression::PatternOptions flags = QRegularExpression::UseUnicodePropertiesOption;
    if (!options.caseSensitive)
        flags |= QRegularExpression::CaseInsensitiveOption;

    return QRegularExpression(pattern, flags);
}

SearchResult SearchEngine::findAll(const QString &haystack, const SearchOptions &options)
{
    SearchResult result;
    if (options.query.isEmpty())
        return result;

    const int cap = qMax(1, options.maxMatches);

    if (!options.regex) {
        const QString needle = options.query;
        const Qt::CaseSensitivity cs = options.caseSensitive ? Qt::CaseSensitive : Qt::CaseInsensitive;
        int from = 0;
        while (from <= haystack.size() - needle.size()) {
            const int pos = haystack.indexOf(needle, from, cs);
            if (pos < 0)
                break;
            if (!options.wholeWord || isWholeWordAt(haystack, pos, needle.size())) {
                if (result.matches.size() >= cap) {
                    result.truncated = true;
                    break;
                }
                SearchMatch m;
                m.position = pos;
                m.length = needle.size();
                result.matches.append(m);
            }
            from = pos + qMax(1, needle.size());
        }
        result.totalCount = result.matches.size();
        return result;
    }

    const QRegularExpression re = buildRegex(options);
    if (!re.isValid()) {
        result.error = QStringLiteral("正则表达式无效：%1（位置 %2）")
                           .arg(re.errorString())
                           .arg(re.patternErrorOffset());
        return result;
    }

    QRegularExpressionMatchIterator it = re.globalMatch(haystack);
    while (it.hasNext()) {
        const QRegularExpressionMatch m = it.next();
        const int length = m.capturedLength(0);
        // 零宽匹配对编辑查找没有意义，直接跳过（也避免死循环）。
        if (length <= 0)
            continue;
        if (result.matches.size() >= cap) {
            result.truncated = true;
            break;
        }
        SearchMatch sm;
        sm.position = m.capturedStart(0);
        sm.length = length;
        result.matches.append(sm);
    }
    result.totalCount = result.matches.size();
    return result;
}

int SearchEngine::nextMatchIndex(const QVector<SearchMatch> &matches, int cursorPosition, bool forward, bool wrap)
{
    if (matches.isEmpty())
        return -1;

    if (forward) {
        for (int i = 0; i < matches.size(); ++i) {
            if (matches.at(i).position >= cursorPosition)
                return i;
        }
        return wrap ? 0 : -1;
    }

    for (int i = matches.size() - 1; i >= 0; --i) {
        if (matches.at(i).position < cursorPosition)
            return i;
    }
    return wrap ? matches.size() - 1 : -1;
}

int SearchEngine::matchIndexAt(const QVector<SearchMatch> &matches, int cursorPosition)
{
    for (int i = 0; i < matches.size(); ++i) {
        const SearchMatch &m = matches.at(i);
        if (cursorPosition >= m.position && cursorPosition <= m.position + m.length)
            return i;
    }
    return -1;
}

} // namespace quillpad

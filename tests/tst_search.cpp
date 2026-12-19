#include <QtTest>

#include "core/SearchEngine.h"

using namespace quillpad;

class TestSearch : public QObject
{
    Q_OBJECT

private slots:
    void literalCount();
    void caseSensitivity();
    void wholeWord();
    void regexSearch();
    void invalidRegex();
    void zeroWidthRegexSkipped();
    void nextPrevWrap();
    void highlightedLimit();
    void replaceThenRecount();
    void nonOverlapping();
};

void TestSearch::literalCount()
{
    SearchOptions o;
    o.query = QStringLiteral("ab");
    const SearchResult r = SearchEngine::findAll(QStringLiteral("ababab"), o);
    QCOMPARE(r.totalCount, 3);
    QCOMPARE(r.matches.size(), 3);
    QCOMPARE(r.matches.at(0).position, 0);
    QCOMPARE(r.matches.at(1).position, 2);
    QCOMPARE(r.matches.at(2).position, 4);
}

void TestSearch::caseSensitivity()
{
    SearchOptions o;
    o.query = QStringLiteral("Hello");
    o.caseSensitive = false;
    QCOMPARE(SearchEngine::findAll(QStringLiteral("hello HELLO Hello"), o).totalCount, 3);

    o.caseSensitive = true;
    QCOMPARE(SearchEngine::findAll(QStringLiteral("hello HELLO Hello"), o).totalCount, 1);
}

void TestSearch::wholeWord()
{
    SearchOptions o;
    o.query = QStringLiteral("cat");
    o.wholeWord = true;
    const SearchResult r = SearchEngine::findAll(QStringLiteral("cat concatenate cat_cat cat"), o);
    QCOMPARE(r.totalCount, 2);   // 首尾独立单词；concatenate 与 cat_cat 不算

    o.wholeWord = false;
    QCOMPARE(SearchEngine::findAll(QStringLiteral("cat concatenate cat_cat cat"), o).totalCount, 5);
}

void TestSearch::regexSearch()
{
    SearchOptions o;
    o.query = QStringLiteral("\\d+");
    o.regex = true;
    const SearchResult r = SearchEngine::findAll(QStringLiteral("a1 bb22 c333"), o);
    QCOMPARE(r.totalCount, 3);
    QCOMPARE(r.matches.at(2).length, 3);
}

void TestSearch::invalidRegex()
{
    SearchOptions o;
    o.query = QStringLiteral("([a-z");
    o.regex = true;
    const SearchResult r = SearchEngine::findAll(QStringLiteral("abc"), o);
    QVERIFY(!r.error.isEmpty());
    QCOMPARE(r.totalCount, 0);
}

void TestSearch::zeroWidthRegexSkipped()
{
    SearchOptions o;
    o.query = QStringLiteral("a*");
    o.regex = true;
    const SearchResult r = SearchEngine::findAll(QStringLiteral("aaa"), o);
    QVERIFY(r.totalCount <= 1);
    for (const SearchMatch &m : r.matches)
        QVERIFY(m.length > 0);
}

void TestSearch::nextPrevWrap()
{
    SearchOptions o;
    o.query = QStringLiteral("x");
    const SearchResult r = SearchEngine::findAll(QStringLiteral("x..x..x"), o);
    QCOMPARE(r.matches.size(), 3);

    QCOMPARE(SearchEngine::nextMatchIndex(r.matches, 1, true, true), 1);
    QCOMPARE(SearchEngine::nextMatchIndex(r.matches, 7, true, true), 0);   // 回绕
    QCOMPARE(SearchEngine::nextMatchIndex(r.matches, 0, false, true), 2);  // 向前回绕到末尾
    QCOMPARE(SearchEngine::nextMatchIndex(r.matches, 7, false, true), 2);
    QCOMPARE(SearchEngine::nextMatchIndex(r.matches, 7, true, false), -1);

    QCOMPARE(SearchEngine::matchIndexAt(r.matches, 7), 2);
    QCOMPARE(SearchEngine::matchIndexAt(r.matches, 2), -1);
}

void TestSearch::highlightedLimit()
{
    SearchOptions o;
    o.query = QStringLiteral("a");
    const SearchResult r = SearchEngine::findAll(QString(6000, QLatin1Char('a')), o);
    QCOMPARE(r.totalCount, 6000);
    QCOMPARE(r.highlighted(5000).size(), 5000);
    QCOMPARE(r.highlighted(0).size(), 6000);
}

void TestSearch::replaceThenRecount()
{
    QString text = QStringLiteral("foo bar foo baz foo");
    SearchOptions o;
    o.query = QStringLiteral("foo");
    QCOMPARE(SearchEngine::findAll(text, o).totalCount, 3);

    text.replace(QStringLiteral("foo"), QStringLiteral("qux"));
    QCOMPARE(SearchEngine::findAll(text, o).totalCount, 0);
}

void TestSearch::nonOverlapping()
{
    SearchOptions o;
    o.query = QStringLiteral("aa");
    QCOMPARE(SearchEngine::findAll(QStringLiteral("aaaaa"), o).totalCount, 2);
}

QTEST_GUILESS_MAIN(TestSearch)
#include "tst_search.moc"

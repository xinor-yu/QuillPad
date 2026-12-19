#include <QtTest>

#include "core/EolDetector.h"

using namespace quillpad;

class TestEol : public QObject
{
    Q_OBJECT

private slots:
    void scan_data();
    void scan();
    void dominant_data();
    void dominant();
    void toEol();
    void toBytes();
    void mixedFlag();
    void emptyHasNoEol();
};

void TestEol::scan_data()
{
    QTest::addColumn<QByteArray>("bytes");
    QTest::addColumn<int>("crlf");
    QTest::addColumn<int>("lf");
    QTest::addColumn<int>("cr");

    QTest::newRow("lf") << QByteArray("a\nb\nc", 5) << 0 << 2 << 0;
    QTest::newRow("crlf") << QByteArray("a\r\nb\r\n", 6) << 2 << 0 << 0;
    QTest::newRow("cr") << QByteArray("a\rb\rc", 5) << 0 << 0 << 2;
    QTest::newRow("mixed") << QByteArray("a\r\nb\nc\rd", 9) << 1 << 1 << 1;
    QTest::newRow("crlf-not-lf") << QByteArray("\r\n\r\n", 4) << 2 << 0 << 0;
    QTest::newRow("none") << QByteArray("abc", 3) << 0 << 0 << 0;
}

void TestEol::scan()
{
    QFETCH(QByteArray, bytes);
    QFETCH(int, crlf);
    QFETCH(int, lf);
    QFETCH(int, cr);

    const EolStats stats = EolDetector::scan(bytes);
    QCOMPARE(stats.crlf, crlf);
    QCOMPARE(stats.lf, lf);
    QCOMPARE(stats.cr, cr);
    QCOMPARE(stats.total(), crlf + lf + cr);

    // 字节与 QString 两条路径必须一致（内部统一 \n 后，混合信息由原始文本扫描保留）
    const EolStats textStats = EolDetector::scan(QString::fromLatin1(bytes));
    QCOMPARE(textStats.crlf, crlf);
    QCOMPARE(textStats.lf, lf);
    QCOMPARE(textStats.cr, cr);
}

void TestEol::dominant_data()
{
    QTest::addColumn<QByteArray>("bytes");
    QTest::addColumn<int>("expected");

    QTest::newRow("all-lf") << QByteArray("a\nb\nc\n", 6) << int(EolStyle::Lf);
    QTest::newRow("all-crlf") << QByteArray("a\r\nb\r\nc\r\n", 9) << int(EolStyle::Crlf);
    QTest::newRow("all-cr") << QByteArray("a\rb\rc\r", 6) << int(EolStyle::Cr);
    QTest::newRow("mixed-mostly-crlf") << QByteArray("a\r\nb\r\nc\n", 8) << int(EolStyle::Crlf);
    QTest::newRow("mixed-mostly-lf") << QByteArray("a\nb\nc\r\n", 8) << int(EolStyle::Lf);
    QTest::newRow("none") << QByteArray("abc", 3) << int(EolStyle::None);
}

void TestEol::dominant()
{
    QFETCH(QByteArray, bytes);
    QFETCH(int, expected);
    QCOMPARE(int(EolDetector::dominant(bytes)), expected);
}

void TestEol::toEol()
{
    const QString lf = QStringLiteral("a\nb\nc");
    QCOMPARE(EolDetector::toEol(lf, EolStyle::Lf), lf);
    QCOMPARE(EolDetector::toEol(lf, EolStyle::Crlf), QStringLiteral("a\r\nb\r\nc"));
    QCOMPARE(EolDetector::toEol(lf, EolStyle::Cr), QStringLiteral("a\rb\rc"));
    // 已有 CRLF 也必须归一，不能产生 \r\r\n
    QCOMPARE(EolDetector::toEol(QStringLiteral("a\r\nb"), EolStyle::Crlf),
             QStringLiteral("a\r\nb"));
}

void TestEol::toBytes()
{
    const QString lf = QStringLiteral("a\nb");
    QCOMPARE(EolDetector::toBytes(lf, QByteArrayLiteral("\r\n")), QByteArray("a\r\nb", 4));
    QCOMPARE(EolDetector::toBytes(lf, QByteArrayLiteral("\r")), QByteArray("a\rb", 3));
}

void TestEol::mixedFlag()
{
    const EolStats stats = EolDetector::scan(QByteArray("a\r\nb\n", 6));
    QVERIFY(stats.isMixed());
    QCOMPARE(int(stats.dominant()), int(EolStyle::Crlf));
}

void TestEol::emptyHasNoEol()
{
    const EolStats stats = EolDetector::scan(QByteArray());
    QCOMPARE(stats.total(), 0);
    QCOMPARE(int(stats.dominant()), int(EolStyle::None));
}

QTEST_GUILESS_MAIN(TestEol)
#include "tst_eol.moc"

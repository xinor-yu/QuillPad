#include <QtTest>

#include "core/EncodingDetector.h"

using namespace quillpad;

class TestEncodingDetector : public QObject
{
    Q_OBJECT

private slots:
    void bomDetection_data();
    void bomDetection();
    void utf8Validation_data();
    void utf8Validation();
    void gb18030Detection();
    void asciiIsUtf8();
    void invalidBytesAreUnknown();
    void bomWithBrokenBodyIsUnknown();
};

void TestEncodingDetector::bomDetection_data()
{
    QTest::addColumn<QByteArray>("data");
    QTest::addColumn<int>("expected");
    QTest::addColumn<bool>("hadBom");

    QTest::newRow("utf8-bom") << QByteArray("\xEF\xBB\xBFhello", 8)
                              << int(TextEncoding::Utf8Bom) << true;
    QTest::newRow("utf8-bom-cn") << QByteArray("\xEF\xBB\xBF" "\xE4\xB8\xAD", 6)
                                 << int(TextEncoding::Utf8Bom) << true;
    QTest::newRow("utf16le") << QByteArray("\xFF\xFE" "h\0i\0", 6)
                             << int(TextEncoding::Utf16LE) << true;
    QTest::newRow("utf16be") << QByteArray("\xFE\xFF" "\0h\0i", 6)
                             << int(TextEncoding::Utf16BE) << true;
    QTest::newRow("plain-utf8") << QByteArray("hello", 5)
                                << int(TextEncoding::Utf8) << false;
}

void TestEncodingDetector::bomDetection()
{
    QFETCH(QByteArray, data);
    QFETCH(int, expected);
    QFETCH(bool, hadBom);

    const EncodingVerdict v = EncodingDetector::detect(data);
    QVERIFY2(v.valid, qPrintable(v.reason));
    QCOMPARE(int(v.encoding), expected);
    QCOMPARE(v.hadBom, hadBom);
}

void TestEncodingDetector::utf8Validation_data()
{
    QTest::addColumn<QByteArray>("data");
    QTest::addColumn<bool>("valid");
    QTest::addColumn<QString>("why");

    QTest::newRow("ascii") << QByteArray("abc", 3) << true << QString();
    QTest::newRow("cn") << QByteArray("\xE4\xB8\xAD\xE6\x96\x87", 6) << true << QString();
    QTest::newRow("emoji") << QByteArray("\xF0\x9F\x98\x80", 4) << true << QString();
    QTest::newRow("overlong-2") << QByteArray("\xC0\xAF", 2) << false << QStringLiteral("起始");
    QTest::newRow("overlong-3") << QByteArray("\xE0\x80\x80", 3) << false << QStringLiteral("过长");
    QTest::newRow("surrogate") << QByteArray("\xED\xA0\x80", 3) << false << QStringLiteral("代理");
    QTest::newRow("too-large-cp") << QByteArray("\xF4\x90\x80\x80", 4) << false << QStringLiteral("越界");
    QTest::newRow("truncated") << QByteArray("\xE4\xB8", 2) << false << QStringLiteral("截断");
    QTest::newRow("lone-continuation") << QByteArray("\x80\x80", 2) << false << QStringLiteral("起始");
    QTest::newRow("5-byte-start") << QByteArray("\xF8\x88\x80\x80\x80", 5) << false << QStringLiteral("起始");
}

void TestEncodingDetector::utf8Validation()
{
    QFETCH(QByteArray, data);
    QFETCH(bool, valid);
    QFETCH(QString, why);

    QString reason;
    QCOMPARE(EncodingDetector::isValidUtf8(data, &reason), valid);
    if (!why.isEmpty())
        QVERIFY2(reason.contains(why), qPrintable(reason));
}

void TestEncodingDetector::gb18030Detection()
{
    // 中文“中文测试”的 GB18030 字节
    const QByteArray gb("\xD6\xD0\xCE\xC4\xB2\xE2\xCA\xD4", 8);
    QVERIFY(EncodingDetector::isValidGb18030(gb));
    const EncodingVerdict v = EncodingDetector::detect(gb);
    QVERIFY2(v.valid, qPrintable(v.reason));
    QCOMPARE(int(v.encoding), int(TextEncoding::Gb18030));
}

void TestEncodingDetector::asciiIsUtf8()
{
    const EncodingVerdict v = EncodingDetector::detect(QByteArray("plain text\n", 11));
    QVERIFY(v.valid);
    QCOMPARE(int(v.encoding), int(TextEncoding::Utf8));
    QVERIFY(!v.hadBom);
}

void TestEncodingDetector::invalidBytesAreUnknown()
{
    // 0xFF 在 UTF-8 与 GB18030 中都非法
    const EncodingVerdict v = EncodingDetector::detect(QByteArray("\xFF\xFF", 2));
    QVERIFY(!v.valid);
    QCOMPARE(int(v.encoding), int(TextEncoding::Unknown));
}

void TestEncodingDetector::bomWithBrokenBodyIsUnknown()
{
    // UTF-8 BOM + 非法字节：不能仅凭 BOM 就宣称有效
    const EncodingVerdict v = EncodingDetector::detect(QByteArray("\xEF\xBB\xBF\xFF", 4));
    QVERIFY(!v.valid);
    QCOMPARE(int(v.encoding), int(TextEncoding::Unknown));
}

QTEST_GUILESS_MAIN(TestEncodingDetector)
#include "tst_encodingdetector.moc"

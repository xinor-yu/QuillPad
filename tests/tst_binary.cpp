#include <QtTest>

#include "core/BinaryDetector.h"
#include "core/DocumentCodec.h"
#include "core/LargeFilePolicy.h"

#include <QFile>
#include <QTemporaryDir>

using namespace quillpad;

class TestBinary : public QObject
{
    Q_OBJECT

private slots:
    void nulInFirst8kIsBinary();
    void nulAfter8kIsIgnored();
    void controlRatioBoundary();
    void textControlCharsAreAllowed();
    void binaryCodecIsReadOnly();
    void emptyIsNotBinary();
};

void TestBinary::nulInFirst8kIsBinary()
{
    QByteArray data("hello\0world", 11);
    const BinaryVerdict v = BinaryDetector::inspect(data);
    QVERIFY(v.binary);
    QCOMPARE(v.nulCount, 1);
    QVERIFY(!v.reason.isEmpty());
}

void TestBinary::nulAfter8kIsIgnored()
{
    QByteArray data(9000, 'a');
    data[8500] = '\0';
    const BinaryVerdict v = BinaryDetector::inspect(data);
    QVERIFY(!v.binary);
}

void TestBinary::controlRatioBoundary()
{
    // 100 字节，31 个控制字符 → 31% > 30% → 二进制
    QByteArray high(100, 'a');
    for (int i = 0; i < 31; ++i)
        high[i] = '\x01';
    QVERIFY(BinaryDetector::inspect(high).binary);

    // 30 个 → 30%，不超过阈值 → 非二进制
    QByteArray low(100, 'a');
    for (int i = 0; i < 30; ++i)
        low[i] = '\x01';
    QVERIFY(!BinaryDetector::inspect(low).binary);
}

void TestBinary::textControlCharsAreAllowed()
{
    QByteArray data;
    for (int i = 0; i < 100; ++i)
        data.append(i % 2 ? '\t' : '\n');
    QVERIFY(!BinaryDetector::inspect(data).binary);
}

void TestBinary::binaryCodecIsReadOnly()
{
    QByteArray data("MZ\x90\x00\x03\x00\x00\x00", 8);
    DocumentCodec codec;
    QVERIFY(codec.loadFromBytes(data));
    QVERIFY(codec.isBinary());
    QVERIFY(codec.isReadOnlyByDefault());
    QVERIFY(!codec.readOnlyReason().isEmpty());

    // 未修改保存仍必须字节一致
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("bin.dat"));
    QVERIFY(codec.saveToFile(path));
    QFile f(path);
    QVERIFY(f.open(QIODevice::ReadOnly));
    QCOMPARE(f.readAll(), data);
}

void TestBinary::emptyIsNotBinary()
{
    QVERIFY(!BinaryDetector::inspect(QByteArray()).binary);
}

QTEST_GUILESS_MAIN(TestBinary)
#include "tst_binary.moc"

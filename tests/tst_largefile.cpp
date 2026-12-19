#include <QtTest>

#include "core/LargeFilePolicy.h"

using namespace quillpad;

class TestLargeFile : public QObject
{
    Q_OBJECT

private slots:
    void thresholdBoundary_data();
    void thresholdBoundary();
    void chunkSize();
    void previewThreshold();
    void humanSize();
};

void TestLargeFile::thresholdBoundary_data()
{
    QTest::addColumn<qint64>("size");
    QTest::addColumn<bool>("expected");

    QTest::newRow("0") << qint64(0) << false;
    QTest::newRow("1MB") << qint64(1 * 1024 * 1024) << false;
    QTest::newRow("32MB-1") << (LargeFilePolicy::threshold() - 1) << false;
    QTest::newRow("32MB") << LargeFilePolicy::threshold() << true;
    QTest::newRow("32MB+1") << (LargeFilePolicy::threshold() + 1) << true;
    QTest::newRow("100MB") << qint64(100) * 1024 * 1024 << true;
}

void TestLargeFile::thresholdBoundary()
{
    QFETCH(qint64, size);
    QFETCH(bool, expected);
    QCOMPARE(LargeFilePolicy::isTooLarge(size), expected);
}

void TestLargeFile::chunkSize()
{
    QCOMPARE(LargeFilePolicy::kChunkBytes, 1024 * 1024);
    QVERIFY(LargeFilePolicy::threshold() == 32LL * 1024 * 1024);
}

void TestLargeFile::previewThreshold()
{
    QVERIFY(LargeFilePolicy::previewAllowed(1024));
    QVERIFY(LargeFilePolicy::previewAllowed(2LL * 1024 * 1024));
    QVERIFY(!LargeFilePolicy::previewAllowed(2LL * 1024 * 1024 + 1));
}

void TestLargeFile::humanSize()
{
    QCOMPARE(LargeFilePolicy::humanSize(512), QStringLiteral("512 B"));
    QCOMPARE(LargeFilePolicy::humanSize(1024), QStringLiteral("1.0 KB"));
    QCOMPARE(LargeFilePolicy::humanSize(32LL * 1024 * 1024), QStringLiteral("32.00 MB"));
}

QTEST_GUILESS_MAIN(TestLargeFile)
#include "tst_largefile.moc"

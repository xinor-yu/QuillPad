#include <QtTest>

#include "core/DocumentCodec.h"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>

using namespace quillpad;

class TestPaths : public QObject
{
    Q_OBJECT

private slots:
    void chineseAndSpacePath();
    void unicodeContentRoundtrip();
    void longPath();
    void saveCreatesNewFile();
    void missingFileErrorIsChinese();
};

void TestPaths::chineseAndSpacePath()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString sub = dir.filePath(QStringLiteral("中文 目录 带空格"));
    QVERIFY(QDir().mkpath(sub));
    const QString path = sub + QStringLiteral("/文件 名.txt");

    DocumentCodec codec;
    QVERIFY(codec.loadFromBytes(QStringLiteral("内容\n").toUtf8(), path));
    QVERIFY(codec.saveToFile(path));
    QVERIFY(QFile::exists(path));

    DocumentCodec again;
    QVERIFY(again.loadFromFile(path));
    QCOMPARE(again.text(), QStringLiteral("内容\n"));
    QCOMPARE(again.path(), path);
}

void TestPaths::unicodeContentRoundtrip()
{
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("中文 名.txt"));
    const QString content = QStringLiteral("第一行\n第二行 with spaces\n第三行😀\n");

    DocumentCodec codec;
    QVERIFY(codec.loadFromBytes(content.toUtf8(), path));
    codec.setTextQuiet(content);
    codec.setDirty(true);
    QVERIFY(codec.saveToFile(path, content));

    DocumentCodec reload;
    QVERIFY(reload.loadFromFile(path));
    QCOMPARE(reload.text(), content);
    QCOMPARE(int(reload.encoding()), int(TextEncoding::Utf8));
}

void TestPaths::longPath()
{
    QTemporaryDir dir;
    QString sub = dir.path();
    for (int i = 0; i < 8; ++i)
        sub += QStringLiteral("/长路径子目录1234567890");
    QVERIFY2(QDir().mkpath(sub), qPrintable(sub));
    const QString path = sub + QStringLiteral("/长文件名测试.txt");
    QVERIFY2(path.size() > 150, "长路径样本应足够长");

    const QByteArray data = QStringLiteral("long path content\n").toUtf8();
    DocumentCodec codec;
    QVERIFY(codec.loadFromBytes(data, path));
    QVERIFY2(codec.saveToFile(path), qPrintable(path));
    QVERIFY(QFile::exists(path));
}

void TestPaths::saveCreatesNewFile()
{
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("新建 文件.txt"));
    DocumentCodec codec;
    codec.setTextQuiet(QStringLiteral("hello\n"));
    codec.setDirty(true);
    QVERIFY(codec.saveToFile(path));
    QVERIFY(QFile::exists(path));
}

void TestPaths::missingFileErrorIsChinese()
{
    DocumentCodec codec;
    QString error;
    QVERIFY(!codec.loadFromFile(QStringLiteral("Z:/不存在/文件.txt"), &error));
    QVERIFY(!error.isEmpty());
    QVERIFY(error.contains(QStringLiteral("文件")));
}

QTEST_GUILESS_MAIN(TestPaths)
#include "tst_paths.moc"

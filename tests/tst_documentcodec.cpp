#include <QtTest>

#include "core/DocumentCodec.h"

#include <QFile>
#include <QTemporaryDir>

using namespace quillpad;

namespace {
QByteArray gb18030(const QString &text)
{
    QTextCodec *codec = QTextCodec::codecForName("GB18030");
    QTextCodec::ConverterState state;
    state.flags = QTextCodec::IgnoreHeader;
    return codec->fromUnicode(text.constData(), text.size(), &state);
}
} // namespace

class TestDocumentCodec : public QObject
{
    Q_OBJECT

private slots:
    void gb18030CannotEncodeEmoji();
    void convertToUtf8ForSave();
    void bomPreservedAfterEdit();
    void unknownEncodingIsReadOnly();
    void reinterpretUnknownAsLatin1();
    void largeFileMarkedReadOnly();
    void missingFileHasStructuredError();
    void editThenSaveKeepsEncodingAndEol();
    void saveToNewPathUpdatesPath();
};

void TestDocumentCodec::gb18030CannotEncodeEmoji()
{
    const QByteArray bytes = gb18030(QStringLiteral("中文"));
    DocumentCodec codec;
    QVERIFY(codec.loadFromBytes(bytes));
    QCOMPARE(int(codec.encoding()), int(TextEncoding::Gb18030));

    codec.setTextQuiet(QStringLiteral("中文😀"));
    codec.setDirty(true);
    QVERIFY(!codec.canEncodeCurrentText());

    QByteArray out;
    QString error;
    QVERIFY2(!codec.buildSaveBytes(codec.text(), &out, &error), "GB18030 不应能表示 emoji");
    QVERIFY(!error.isEmpty());
}

void TestDocumentCodec::convertToUtf8ForSave()
{
    const QByteArray bytes = gb18030(QStringLiteral("中文"));
    DocumentCodec codec;
    QVERIFY(codec.loadFromBytes(bytes));
    codec.setTextQuiet(QStringLiteral("中文😀"));
    codec.setDirty(true);

    QString error;
    QVERIFY2(codec.convertToUtf8ForSave(&error), qPrintable(error));
    QCOMPARE(int(codec.encoding()), int(TextEncoding::Utf8));

    QByteArray out;
    QVERIFY2(codec.buildSaveBytes(codec.text(), &out, &error), qPrintable(error));
    // UTF-8 编码的“中文😀”
    QVERIFY(out.contains(QByteArray("\xF0\x9F\x98\x80", 4)));
    QVERIFY(out.startsWith(QByteArray("\xE4\xB8\xAD", 3)));
}

void TestDocumentCodec::bomPreservedAfterEdit()
{
    QByteArray bytes("\xEF\xBB\xBFhello", 8);
    DocumentCodec codec;
    QVERIFY(codec.loadFromBytes(bytes));
    QCOMPARE(int(codec.encoding()), int(TextEncoding::Utf8Bom));
    QVERIFY(codec.hadBom());

    QCOMPARE(codec.text(), QStringLiteral("hello"));

    codec.setTextQuiet(QStringLiteral("hello world"));
    codec.setDirty(true);
    QByteArray out;
    QVERIFY(codec.buildSaveBytes(codec.text(), &out));
    QVERIFY(out.startsWith(QByteArray("\xEF\xBB\xBF", 3)));

    // 保存后编辑内容生效，BOM 仍在
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("bom.txt"));
    QVERIFY(codec.saveToFile(path, codec.text()));
    QFile f(path);
    QVERIFY(f.open(QIODevice::ReadOnly));
    const QByteArray saved = f.readAll();
    QVERIFY(saved.startsWith(QByteArray("\xEF\xBB\xBF", 3)));
    QCOMPARE(saved.mid(3), QByteArray("hello world", 11));
}

void TestDocumentCodec::unknownEncodingIsReadOnly()
{
    DocumentCodec codec;
    QVERIFY(codec.loadFromBytes(QByteArray("\xFF\xFF", 2)));
    QVERIFY(codec.isUnknownEncoding());
    QVERIFY(codec.isReadOnlyByDefault());
    QVERIFY(codec.readOnlyReason().contains(QStringLiteral("编码")));
    // 保底 Latin-1 显示：每字节一个字符，可逆
    QCOMPARE(codec.text().size(), 2);
}

void TestDocumentCodec::reinterpretUnknownAsLatin1()
{
    DocumentCodec codec;
    QVERIFY(codec.loadFromBytes(QByteArray("\xFF\xFE", 2)));  // 会被当作 UTF-16 BOM 但正文非法
    // 注：FF FE + 空正文是合法 UTF-16LE，这里改用单字节非法样例
    codec.loadFromBytes(QByteArray("\x80\x81", 2));
    QVERIFY(codec.isUnknownEncoding());

    QString error;
    QVERIFY2(codec.reinterpretAs(TextEncoding::Latin1, &error), qPrintable(error));
    QVERIFY(!codec.isUnknownEncoding());
    QCOMPARE(codec.text().size(), 2);
}

void TestDocumentCodec::largeFileMarkedReadOnly()
{
    QByteArray data(33 * 1024 * 1024, 'a');
    data.append('\n');
    DocumentCodec codec;
    QVERIFY(codec.loadFromBytes(data));
    QVERIFY(codec.isLargeFile());
    QVERIFY(codec.readOnlyReason().contains(QStringLiteral("32 MB")));
}

void TestDocumentCodec::missingFileHasStructuredError()
{
    DocumentCodec codec;
    QString error;
    QVERIFY(!codec.loadFromFile(QStringLiteral("Z:/definitely/not/here.txt"), &error));
    QVERIFY(!error.isEmpty());
}

void TestDocumentCodec::editThenSaveKeepsEncodingAndEol()
{
    const QByteArray bytes = gb18030(QStringLiteral("第一行\r\n第二行\r\n"));
    DocumentCodec codec;
    QVERIFY(codec.loadFromBytes(bytes));
    QCOMPARE(int(codec.dominantEol()), int(EolStyle::Crlf));

    codec.setTextQuiet(QStringLiteral("第一行\n第二行\n第三行\n"));
    codec.setDirty(true);

    QByteArray out;
    QVERIFY(codec.buildSaveBytes(codec.text(), &out));
    QVERIFY(out.endsWith(gb18030(QStringLiteral("第三行")) + QByteArray("\r\n")));
    QVERIFY(!out.contains(QByteArray("\n")) || out.contains(QByteArray("\r\n")));
}

void TestDocumentCodec::saveToNewPathUpdatesPath()
{
    DocumentCodec codec;
    QVERIFY(codec.loadFromBytes(QByteArray("abc", 3), QStringLiteral("old.txt")));
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("new.txt"));
    QVERIFY(codec.saveToFile(path));
    QCOMPARE(codec.path(), path);
    QVERIFY(QFile::exists(path));
}

QTEST_GUILESS_MAIN(TestDocumentCodec)
#include "tst_documentcodec.moc"

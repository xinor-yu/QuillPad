#include <QtTest>

#include "core/DocumentCodec.h"
#include "core/EolDetector.h"

#include <QFile>
#include <QTemporaryDir>

using namespace quillpad;

namespace {

QByteArray buildBytes(const QString &contentWithLf, TextEncoding encoding, bool bom,
                      const QByteArray &eol, bool trailingNewline)
{
    QString text = contentWithLf;
    text.replace(QLatin1String("\n"), QString::fromLatin1(eol));
    if (trailingNewline)
        text += QString::fromLatin1(eol);

    QTextCodec *codec = nullptr;
    switch (encoding) {
    case TextEncoding::Utf8:
    case TextEncoding::Utf8Bom:
        codec = QTextCodec::codecForName("UTF-8");
        break;
    case TextEncoding::Utf16LE:
        codec = QTextCodec::codecForName("UTF-16LE");
        break;
    case TextEncoding::Utf16BE:
        codec = QTextCodec::codecForName("UTF-16BE");
        break;
    case TextEncoding::Gb18030:
        codec = QTextCodec::codecForName("GB18030");
        break;
    default:
        break;
    }
    QByteArray bytes;
    if (codec) {
        QTextCodec::ConverterState state;
        state.flags = QTextCodec::IgnoreHeader;   // 测试夹具不允许 Qt 自动加 BOM
        bytes = codec->fromUnicode(text.constData(), text.size(), &state);
        if (state.invalidChars > 0)
            bytes.clear();
    }

    if (bom) {
        if (encoding == TextEncoding::Utf8Bom)
            bytes.prepend(QByteArray("\xEF\xBB\xBF", 3));
        else if (encoding == TextEncoding::Utf16LE)
            bytes.prepend(QByteArray("\xFF\xFE", 2));
        else if (encoding == TextEncoding::Utf16BE)
            bytes.prepend(QByteArray("\xFE\xFF", 2));
    }
    return bytes;
}

QString contentFor(TextEncoding encoding)
{
    if (encoding == TextEncoding::Gb18030)
        return QStringLiteral("第一行中文\nsecond line\n第三行尾");
    return QStringLiteral("第一行中文\nsecond line\n第三行尾😀");
}

QString eolId(EolStyle style)
{
    switch (style) {
    case EolStyle::Crlf: return QStringLiteral("CRLF");
    case EolStyle::Cr:   return QStringLiteral("CR");
    default:             return QStringLiteral("LF");
    }
}

} // namespace

class TestRoundTrip : public QObject
{
    Q_OBJECT

private slots:
    void matrix_data();
    void matrix();
    void emptyFile();
    void noTrailingNewlinePreserved();
    void asciiWithCrOnly();
};

void TestRoundTrip::matrix_data()
{
    QTest::addColumn<int>("encoding");
    QTest::addColumn<int>("eol");
    QTest::addColumn<bool>("trailing");
    QTest::addColumn<QByteArray>("bytes");

    struct EncCase { TextEncoding enc; bool bom; };
    const QVector<EncCase> encodings = {
        { TextEncoding::Utf8, false },
        { TextEncoding::Utf8Bom, true },
        { TextEncoding::Utf16LE, true },
        { TextEncoding::Utf16BE, true },
        { TextEncoding::Gb18030, false },
    };
    const QVector<EolStyle> eols = { EolStyle::Lf, EolStyle::Crlf, EolStyle::Cr };

    for (const EncCase &e : encodings) {
        for (EolStyle eol : eols) {
            for (bool trailing : { false, true }) {
                const QByteArray bytes = buildBytes(contentFor(e.enc), e.enc, e.bom,
                                                    EolDetector::eolBytes(eol), trailing);
                const QString name = QStringLiteral("%1-%2-%3")
                                         .arg(encodingShortId(e.enc), eolId(eol),
                                              trailing ? QStringLiteral("tail") : QStringLiteral("notail"));
                QTest::newRow(qPrintable(name)) << int(e.enc) << int(eol) << trailing << bytes;
            }
        }
    }
}

void TestRoundTrip::matrix()
{
    QFETCH(int, encoding);
    QFETCH(int, eol);
    QFETCH(bool, trailing);
    QFETCH(QByteArray, bytes);

    QVERIFY2(!bytes.isEmpty(), "fixture generation failed");
    const TextEncoding enc = static_cast<TextEncoding>(encoding);

    DocumentCodec codec;
    QString error;
    QVERIFY2(codec.loadFromBytes(bytes, QStringLiteral("fixture.txt"), &error), qPrintable(error));
    QCOMPARE(int(codec.encoding()), int(enc));

    // 1) 未修改保存：必须写回原始字节（结构性保证）
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("out.bin"));
    QVERIFY2(codec.saveToFile(path, &error), qPrintable(error));
    QFile file(path);
    QVERIFY(file.open(QIODevice::ReadOnly));
    QCOMPARE(file.readAll(), bytes);
    file.close();

    // 2) 强制按编码/EOL/BOM 重建：同样必须字节一致
    DocumentCodec rebuilt;
    QVERIFY(rebuilt.loadFromBytes(bytes));
    rebuilt.setDirty(true);
    QByteArray encoded;
    QVERIFY2(rebuilt.buildSaveBytes(rebuilt.text(), &encoded, &error), qPrintable(error));
    QCOMPARE(encoded, bytes);

    // 3) 显式 setDirty 后保存（走重建路径）
    const QString path2 = dir.filePath(QStringLiteral("out2.bin"));
    QVERIFY2(rebuilt.saveToFile(path2, rebuilt.text(), &error), qPrintable(error));
    QFile file2(path2);
    QVERIFY(file2.open(QIODevice::ReadOnly));
    QCOMPARE(file2.readAll(), bytes);

    Q_UNUSED(eol);
    Q_UNUSED(trailing);
}

void TestRoundTrip::emptyFile()
{
    DocumentCodec codec;
    QVERIFY(codec.loadFromBytes(QByteArray(), QStringLiteral("empty.txt")));
    QCOMPARE(codec.text(), QString());
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("empty.txt"));
    QVERIFY(codec.saveToFile(path));
    QFile f(path);
    QVERIFY(f.open(QIODevice::ReadOnly));
    QCOMPARE(f.readAll(), QByteArray());
}

void TestRoundTrip::noTrailingNewlinePreserved()
{
    const QByteArray bytes("line1\nline2", 11);
    DocumentCodec codec;
    QVERIFY(codec.loadFromBytes(bytes));
    QVERIFY(!codec.hasTrailingNewline());

    DocumentCodec edited;
    QVERIFY(edited.loadFromBytes(bytes));
    edited.setTextQuiet(QStringLiteral("line1\nline2"));
    edited.setDirty(true);
    QByteArray out;
    QVERIFY(edited.buildSaveBytes(edited.text(), &out));
    QCOMPARE(out, bytes);
}

void TestRoundTrip::asciiWithCrOnly()
{
    const QByteArray bytes("a\rb\rc", 5);
    DocumentCodec codec;
    QVERIFY(codec.loadFromBytes(bytes));
    QCOMPARE(int(codec.dominantEol()), int(EolStyle::Cr));
    QCOMPARE(codec.text(), QStringLiteral("a\nb\nc"));
    QByteArray out;
    QVERIFY(codec.buildSaveBytes(codec.text(), &out));
    QCOMPARE(out, bytes);
}

QTEST_GUILESS_MAIN(TestRoundTrip)
#include "tst_roundtrip.moc"

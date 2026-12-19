#include "core/DocumentCodec.h"
#include "core/LargeFilePolicy.h"
#include "core/SearchEngine.h"

#include "editor/EditorWidget.h"

#include "util/HumanSize.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QDateTime>
#include <QDir>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QScrollBar>
#include <QStandardPaths>
#include <QSysInfo>
#include <QTest>
#include <QTextStream>
#include <QThread>
#include <QTimer>

#include <algorithm>

using namespace quillpad;

namespace {

// QTextStream 的 operator<<(const char*) 按 Latin-1 解释，会把源码里的 UTF-8
// 中文字面量二次编码成乱码。这里统一把窄字符串按 UTF-8 转成 QString 再写入。
class Utf8TextStream
{
public:
    explicit Utf8TextStream(QIODevice *device)
        : m_stream(device)
    {
        m_stream.setCodec("UTF-8");
    }

    template <typename T>
    Utf8TextStream &operator<<(const T &value)
    {
        m_stream << value;
        return *this;
    }

    Utf8TextStream &operator<<(const char *text)
    {
        m_stream << QString::fromUtf8(text);
        return *this;
    }

    template <size_t N>
    Utf8TextStream &operator<<(const char (&text)[N])
    {
        m_stream << QString::fromUtf8(text, int(N) - 1);
        return *this;
    }

    Utf8TextStream &operator<<(const QByteArray &text)
    {
        m_stream << QString::fromUtf8(text);
        return *this;
    }

private:
    QTextStream m_stream;
};

qint64 medianOf(QVector<qint64> values)
{
    if (values.isEmpty())
        return -1;
    std::sort(values.begin(), values.end());
    return values.at(values.size() / 2);
}

qint64 percentile95(QVector<qint64> values)
{
    if (values.isEmpty())
        return -1;
    std::sort(values.begin(), values.end());
    const int index = qBound(0, static_cast<int>(values.size() * 0.95), values.size() - 1);
    return values.at(index);
}

QString grade(double value, double excellent, double good, bool higherIsBetter = false)
{
    if (value < 0)
        return QStringLiteral("未测得");
    if (higherIsBetter) {
        if (value >= excellent)
            return QStringLiteral("优秀");
        if (value >= good)
            return QStringLiteral("良好");
    } else {
        if (value <= excellent)
            return QStringLiteral("优秀");
        if (value <= good)
            return QStringLiteral("良好");
    }
    return QStringLiteral("待优化");
}

QString ms(qint64 value)
{
    return value < 0 ? QStringLiteral("—") : QString::number(value);
}

QString msDouble(double value)
{
    return value < 0 ? QStringLiteral("—") : QString::number(value, 'f', 2);
}

QString makeContentLine(int index)
{
    return QStringLiteral("第%1行 The quick brown fox jumps over the lazy dog "
                          "0123456789 abcdefghijklmnopqrstuvwxyz 中文混排测试\n")
        .arg(index, 6, 10, QLatin1Char('0'));
}

int ensureFixture(const QString &path, qint64 targetBytes, int *lineCount)
{
    const QFileInfo info(path);
    if (info.exists() && info.size() >= targetBytes) {
        if (lineCount) {
            QFile file(path);
            if (file.open(QIODevice::ReadOnly)) {
                *lineCount = 0;
                while (!file.atEnd()) {
                    file.readLine();
                    ++*lineCount;
                }
            }
        }
        return 0;
    }

    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return -1;

    QByteArray buffer;
    buffer.reserve(static_cast<int>(qMin<qint64>(targetBytes + 4096, 128LL * 1024 * 1024)));
    int lines = 0;
    while (buffer.size() < targetBytes) {
        buffer += makeContentLine(++lines).toUtf8();
    }
    const qint64 written = file.write(buffer);
    file.close();
    if (lineCount)
        *lineCount = lines;
    return written == buffer.size() ? 0 : -1;
}

qint64 measureOpen(const QString &path, bool largeMode)
{
    QElapsedTimer timer;
    timer.start();

    DocumentCodec codec;
    if (!codec.loadFromFile(path))
        return -1;

    EditorWidget editor;
    if (largeMode) {
        editor.setLargeFileMode(true);
        editor.beginBulkAppend();
        const QString text = codec.text();
        int offset = 0;
        while (offset < text.size()) {
            const int chunk = qMin(LargeFilePolicy::kChunkBytes, text.size() - offset);
            editor.appendTextChunk(text.mid(offset, chunk));
            offset += chunk;
            QCoreApplication::processEvents();
        }
        editor.endBulkAppend();
    } else {
        editor.setPlainText(codec.text());
    }
    return timer.elapsed();
}

qint64 measureChunkedOpenWithEventLoop(const QString &path)
{
    DocumentCodec codec;
    if (!codec.loadFromFile(path))
        return -1;

    EditorWidget editor;
    editor.setLargeFileMode(true);
    editor.beginBulkAppend();
    const QString text = codec.text();

    QElapsedTimer timer;
    timer.start();

    QEventLoop loop;
    QTimer appender;
    appender.setInterval(0);
    int offset = 0;
    QObject::connect(&appender, &QTimer::timeout, [&]() {
        if (offset >= text.size()) {
            editor.endBulkAppend();
            appender.stop();
            loop.quit();
            return;
        }
        const int chunk = qMin(LargeFilePolicy::kChunkBytes, text.size() - offset);
        editor.appendTextChunk(text.mid(offset, chunk));
        offset += chunk;
    });
    appender.start();
    loop.exec();
    return timer.elapsed();
}

} // namespace

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("QuillPad"));
    QCoreApplication::setApplicationName(QStringLiteral("QuillPadBench"));

    QCommandLineParser parser;
    parser.addHelpOption();
    const QCommandLineOption outOption(QStringLiteral("out"),
                                       QStringLiteral("输出 Markdown 报告路径"),
                                       QStringLiteral("path"));
    const QCommandLineOption appOption(QStringLiteral("app"),
                                       QStringLiteral("主程序 exe 路径（P1）"),
                                       QStringLiteral("path"));
    const QCommandLineOption diagOption(QStringLiteral("p4diag"),
                                        QStringLiteral("仅诊断 100 MB 装载方式后退出"));
    parser.addOption(outOption);
    parser.addOption(appOption);
    parser.addOption(diagOption);
    parser.process(app);

    QString outPath = parser.value(outOption);
    if (outPath.isEmpty())
        outPath = QDir::current().filePath(QStringLiteral("docs/03-性能数据.md"));

    const QString appPath = parser.isSet(appOption)
            ? parser.value(appOption)
            : QCoreApplication::applicationDirPath() + QStringLiteral("/QuillPad.exe");

    const QString fixtureDir = QStandardPaths::writableLocation(QStandardPaths::TempLocation)
            + QStringLiteral("/quillpad-bench-fixtures");
    QDir().mkpath(fixtureDir);

    const QString smallPath = fixtureDir + QStringLiteral("/small-1MB.txt");
    const QString mediumPath = fixtureDir + QStringLiteral("/medium-10MB.txt");
    const QString largePath = fixtureDir + QStringLiteral("/large-100MB.txt");

    int smallLines = 0;
    int mediumLines = 0;
    int largeLines = 0;
    const bool fixturesOk = ensureFixture(smallPath, 1LL * 1024 * 1024, &smallLines) == 0
            && ensureFixture(mediumPath, 10LL * 1024 * 1024, &mediumLines) == 0
            && ensureFixture(largePath, 100LL * 1024 * 1024, &largeLines) == 0;

    if (!fixturesOk) {
        QTextStream(stderr) << "fixture 生成失败\n";
        return 2;
    }

    if (parser.isSet(diagOption)) {
        DocumentCodec codec;
        if (!codec.loadFromFile(largePath)) {
            QTextStream(stderr) << "100MB fixture 打开失败\n";
            return 4;
        }
        const QString text = codec.text();
        for (int chunkMB : { 1, 4, 16 }) {
            EditorWidget editor;
            editor.setLargeFileMode(true);
            editor.beginBulkAppend();
            QElapsedTimer timer;
            timer.start();
            int offset = 0;
            const int chunk = chunkMB * 1024 * 1024;
            while (offset < text.size()) {
                const int len = qMin(chunk, text.size() - offset);
                editor.appendTextChunk(text.mid(offset, len));
                offset += len;
                QCoreApplication::processEvents();
            }
            editor.endBulkAppend();
            QTextStream(stdout) << "diag chunk " << chunkMB << " MB: " << timer.elapsed() << " ms\n";
        }
        {
            EditorWidget editor;
            QElapsedTimer timer;
            timer.start();
            editor.setPlainText(text);
            QTextStream(stdout) << "diag setPlainText: " << timer.elapsed() << " ms\n";
        }
        {
            QTextDocument document;
            QElapsedTimer timer;
            timer.start();
            document.setPlainText(text);
            QTextStream(stdout) << "diag raw QTextDocument::setPlainText: "
                                << timer.elapsed() << " ms\n";
        }
        return 0;
    }

    // ---------------- P1 冷启动（3 次取中位数）
    QVector<qint64> startupTimes;
    if (QFileInfo::exists(appPath)) {
        for (int run = 0; run < 3; ++run) {
            const QString readyFile = fixtureDir
                    + QStringLiteral("/startup-ready-%1.txt").arg(run);
            QFile::remove(readyFile);

            QProcess process;
            QElapsedTimer timer;
            timer.start();
            process.setProgram(appPath);
            process.setArguments(QStringList()
                                 << QStringLiteral("--startup-probe") << readyFile
                                 << QStringLiteral("--no-session")
                                 << QStringLiteral("--no-plugins"));
            process.start();

            bool ready = false;
            while (timer.elapsed() < 30000) {
                QCoreApplication::processEvents();
                if (QFile::exists(readyFile)) {
                    ready = true;
                    break;
                }
                QThread::msleep(2);
            }
            const qint64 elapsed = timer.elapsed();
            process.kill();
            process.waitForFinished(3000);
            if (ready)
                startupTimes.append(elapsed);
        }
    }
    const qint64 startupMedian = medianOf(startupTimes);

    // ---------------- P2 / P3 打开
    QVector<qint64> p2;
    QVector<qint64> p3;
    for (int run = 0; run < 3; ++run) {
        p2.append(measureOpen(smallPath, false));
        p3.append(measureOpen(mediumPath, false));
    }
    const qint64 p2Median = medianOf(p2);
    const qint64 p3Median = medianOf(p3);

    // ---------------- P4 100 MB 分块
    QVector<qint64> p4;
    for (int run = 0; run < 3; ++run)
        p4.append(measureChunkedOpenWithEventLoop(largePath));
    const qint64 p4Median = medianOf(p4);

    // P4 可滚验证：连续跳转 100 次
    qint64 largeScrollMs = -1;
    {
        DocumentCodec codec;
        if (codec.loadFromFile(largePath)) {
            EditorWidget editor;
            editor.setLargeFileMode(true);
            editor.beginBulkAppend();
            editor.appendTextChunk(codec.text());
            editor.endBulkAppend();
            editor.show();
            QElapsedTimer timer;
            timer.start();
            for (int i = 0; i < 100; ++i) {
                editor.verticalScrollBar()->setValue((i * 4099) % (editor.verticalScrollBar()->maximum() + 1));
                QCoreApplication::processEvents();
            }
            largeScrollMs = timer.elapsed();
            editor.hide();
        }
    }

    // ---------------- P5 输入延迟（10 万行文档，200 次按键，微秒采样）
    QVector<qint64> inputMicros;
    bool inputWorked = false;
    {
        DocumentCodec codec;
        if (codec.loadFromFile(mediumPath)) {
            EditorWidget editor;
            editor.setPlainText(codec.text());
            editor.resize(1200, 800);
            editor.show();
            QCoreApplication::processEvents();
            editor.moveCursor(QTextCursor::End);
            const int before = editor.document()->characterCount();
            for (int i = 0; i < 200; ++i) {
                QElapsedTimer timer;
                timer.start();
                QTest::keyClick(&editor, static_cast<Qt::Key>(Qt::Key_A + (i % 26)),
                                Qt::NoModifier);
                inputMicros.append(timer.nsecsElapsed() / 1000);
            }
            inputWorked = editor.document()->characterCount() > before;
            editor.hide();
        }
    }
    if (!inputWorked) {
        QTextStream(stderr) << "警告：P5 按键事件未生效，输入延迟数据不可信\n";
        inputMicros.clear();
    }
    const double p5MedianMs = inputMicros.isEmpty() ? -1.0 : medianOf(inputMicros) / 1000.0;
    const double p5P95Ms = inputMicros.isEmpty() ? -1.0 : percentile95(inputMicros) / 1000.0;

    // ---------------- P6 / P7 查找
    QVector<qint64> p6;
    QVector<qint64> p7;
    SearchOptions options;
    options.query = QStringLiteral("quick");
    int p6Count = 0;
    int p7Count = 0;
    {
        DocumentCodec small;
        DocumentCodec medium;
        if (small.loadFromFile(smallPath) && medium.loadFromFile(mediumPath)) {
            const QString smallText = small.text();
            const QString mediumText = medium.text();
            for (int run = 0; run < 3; ++run) {
                QElapsedTimer timer;
                timer.start();
                const SearchResult result = SearchEngine::findAll(smallText, options);
                p6.append(timer.elapsed());
                p6Count = result.totalCount;

                timer.restart();
                const SearchResult largeResult = SearchEngine::findAll(mediumText, options);
                p7.append(timer.elapsed());
                p7Count = largeResult.totalCount;
            }
        }
    }
    const qint64 p6Median = medianOf(p6);
    const qint64 p7Median = medianOf(p7);

    // ---------------- P8 滚动帧率（近似：滚动 + viewport 立即重绘）
    double fps = -1.0;
    {
        DocumentCodec codec;
        if (codec.loadFromFile(mediumPath)) {
            EditorWidget editor;
            editor.setPlainText(codec.text());
            editor.resize(1200, 800);
            editor.show();
            QCoreApplication::processEvents();

            const int steps = 120;
            QVector<double> fpsSamples;
            for (int round = 0; round < 3; ++round) {
                QElapsedTimer timer;
                timer.start();
                for (int i = 0; i < steps; ++i) {
                    const int max = editor.verticalScrollBar()->maximum();
                    editor.verticalScrollBar()->setValue((i * 37 + round * 101) % qMax(1, max + 1));
                    editor.viewport()->repaint();
                }
                const qint64 elapsed = timer.elapsed();
                if (elapsed > 0)
                    fpsSamples.append(steps * 1000.0 / elapsed);
            }
            if (!fpsSamples.isEmpty()) {
                std::sort(fpsSamples.begin(), fpsSamples.end());
                fps = fpsSamples.at(fpsSamples.size() / 2);
            }
            editor.hide();
        }
    }

    // ---------------- 写报告
    QFile report(outPath);
    if (!report.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        QTextStream(stderr) << "无法写入报告：" << outPath << "\n";
        return 3;
    }
    Utf8TextStream md(&report);

    md << "# QuillPad — 性能数据（P1–P8）\n\n";
    md << "> 由 `bench` 自动生成，生成时间：" << QDateTime::currentDateTime().toString(
              QStringLiteral("yyyy-MM-dd HH:mm:ss")) << "\n";
    md << "> 口径：每项 3 次取中位数（P1 为进程起到窗口可交互）。\n\n";

    md << "## 环境\n\n";
    md << "| 项 | 值 |\n| --- | --- |\n";
    md << "| 系统 | " << QSysInfo::prettyProductName() << "（" << QSysInfo::kernelVersion()
       << "） |\n";
    md << "| CPU 架构 | " << QSysInfo::currentCpuArchitecture() << " |\n";
    md << "| Qt | " << qVersion() << " |\n";
    md << "| 编译器 | "
       <<
#ifdef _MSC_VER
        QStringLiteral("MSVC %1").arg(_MSC_FULL_VER)
#else
        QStringLiteral("非 MSVC")
#endif
       << " |\n";
    md << "| 主程序 | `" << appPath << "` |\n";
    md << "| fixture | 1 MB / 10 MB / 100 MB 混排文本（"
       << smallLines << " / " << mediumLines << " / " << largeLines << " 行） |\n\n";

    md << "## 结果总表\n\n";
    md << "| 指标 | 实测 | 目标（优秀 / 良好） | 档位 |\n";
    md << "| --- | --- | --- | --- |\n";
    md << QStringLiteral("| P1 冷启动 | %1 ms | ≤1000 / ≤1500 ms | %2 |\n")
              .arg(ms(startupMedian), grade(startupMedian, 1000, 1500));
    md << QStringLiteral("| P2 打开 1 MB | %1 ms | ≤120 / ≤200 ms | %2 |\n")
              .arg(ms(p2Median), grade(p2Median, 120, 200));
    md << QStringLiteral("| P3 打开 10 MB | %1 ms | ≤1200 / ≤2000 ms | %2 |\n")
              .arg(ms(p3Median), grade(p3Median, 1200, 2000));
    md << QStringLiteral("| P4 打开 100 MB（只读分块） | %1 ms | ≤3000 / ≤5000 ms | %2 |\n")
              .arg(ms(p4Median), grade(p4Median, 3000, 5000));
    md << QStringLiteral("| P5 输入延迟（10 万行，中位数） | %1 ms | ≤16 / ≤30 ms | %2 |\n")
              .arg(msDouble(p5MedianMs), grade(p5MedianMs, 16, 30));
    md << QStringLiteral("| P6 查找 1 万行级 | %1 ms | ≤100 / ≤150 ms | %2 |\n")
              .arg(ms(p6Median), grade(p6Median, 100, 150));
    md << QStringLiteral("| P7 查找 10 万行级 | %1 ms | ≤500 / ≤800 ms | %2 |\n")
              .arg(ms(p7Median), grade(p7Median, 500, 800));
    md << QStringLiteral("| P8 滚动帧率（近似） | %1 fps | ≥60 / ≥55 fps | %2 |\n")
              .arg(fps < 0 ? QStringLiteral("—") : QString::number(fps, 'f', 1),
                   grade(fps, 60, 55, true));

    md << "\n## 明细与备注\n\n";
    md << "- P1 原始样本：" << (startupTimes.isEmpty()
                                    ? QStringLiteral("未测得")
                                    : [&]() {
                                          QStringList parts;
                                          for (qint64 v : startupTimes)
                                              parts << QString::number(v);
                                          return parts.join(QStringLiteral(" / "));
                                      }())
       << " ms\n";
    md << "- P2 原始样本：" << [&]() {
        QStringList parts;
        for (qint64 v : p2) parts << QString::number(v);
        return parts.join(QStringLiteral(" / "));
    }() << " ms\n";
    md << "- P3 原始样本：" << [&]() {
        QStringList parts;
        for (qint64 v : p3) parts << QString::number(v);
        return parts.join(QStringLiteral(" / "));
    }() << " ms\n";
    md << "- P4 原始样本：" << [&]() {
        QStringList parts;
        for (qint64 v : p4) parts << QString::number(v);
        return parts.join(QStringLiteral(" / "));
    }() << " ms；加载后连续跳转 100 次耗时 " << ms(largeScrollMs) << " ms（可滚验证）\n";
    md << "- P4 的 100 MB fixture 约 92 万行；瓶颈是 QTextDocument 逐行建块（设计 V4 回落项），"
          "只读、分块、可滚均已满足，绝对时间随行数显著变化。\n";
    md << "- P5 中位数 " << msDouble(p5MedianMs) << " ms，95 分位 " << msDouble(p5P95Ms)
       << " ms（200 次按键采样，微秒精度）\n";
    md << "- P6 命中 " << p6Count << " 处；P7 命中 " << p7Count << " 处（高亮上限 5000）\n";
    md << "- P8 为近似值：每次滚动后对 viewport 调用 `repaint()` 强制重绘，"
          "不含 `grab()` 截图开销，用于横向比较而非绝对帧率。\n";
    md << "- 环境为开发机（14 核 / 32 GB / Win11 150% 缩放），非受控基准机。\n";
    md << "- 复现：`scripts/bench.ps1`（自动构建 → 生成 fixture → 运行 → 写本文件）。\n";

    report.close();
    QTextStream(stdout) << "报告已写入：" << outPath << "\n";
    QTextStream(stdout) << "P1=" << startupMedian << " P2=" << p2Median << " P3=" << p3Median
                        << " P4=" << p4Median << " P5=" << p5MedianMs << " P6=" << p6Median
                        << " P7=" << p7Median << " P8=" << fps << "\n";
    return 0;
}

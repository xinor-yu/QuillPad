#include "app/MainWindow.h"

#include "util/Logging.h"

#include <QApplication>
#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QDateTime>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFont>
#include <QIcon>
#include <QTextStream>
#include <QTimer>

#include <cstdio>

int main(int argc, char *argv[])
{
    // 高 DPI 属性必须在 QApplication 之前设置（150% 缩放下不错位）。
    QCoreApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
    QCoreApplication::setAttribute(Qt::AA_UseHighDpiPixmaps);
#if QT_VERSION >= QT_VERSION_CHECK(5, 14, 0)
    QGuiApplication::setHighDpiScaleFactorRoundingPolicy(
        Qt::HighDpiScaleFactorRoundingPolicy::PassThrough);
#endif

    QApplication app(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("QuillPad"));
    QCoreApplication::setOrganizationDomain(QStringLiteral("quillpad.local"));
    QCoreApplication::setApplicationName(QStringLiteral("QuillPad"));
    QCoreApplication::setApplicationVersion(QStringLiteral("1.0.0"));

    quillpad::util::installLogging();
    qInfo() << "QuillPad启动，Qt" << qVersion();

    QApplication::setWindowIcon(QIcon(QStringLiteral(":/icons/app.png")));

    QCommandLineParser parser;
    parser.setApplicationDescription(
        QStringLiteral("QuillPad — 离线多标签文本/笔记编辑器"));
    parser.addHelpOption();
    parser.addVersionOption();
    const QCommandLineOption probeOption(
        QStringLiteral("startup-probe"),
        QStringLiteral("启动就绪后写入该文件（性能基准用）"), QStringLiteral("file"));
    const QCommandLineOption noSessionOption(QStringLiteral("no-session"),
                                             QStringLiteral("不恢复上次会话（基准用）"));
    const QCommandLineOption noPluginsOption(QStringLiteral("no-plugins"),
                                             QStringLiteral("不加载插件（基准用）"));
    parser.addOption(probeOption);
    parser.addOption(noSessionOption);
    parser.addOption(noPluginsOption);
    parser.addPositionalArgument(QStringLiteral("files"), QStringLiteral("要打开的文件"),
                                 QStringLiteral("[files...]"));
    parser.process(app);

    QFont uiFont(QStringLiteral("Microsoft YaHei UI"));
    uiFont.setPointSize(9);
    app.setFont(uiFont);

    quillpad::MainWindow window;
    window.setStartupPaths(parser.positionalArguments());
    window.setStartupOptions(!parser.isSet(noSessionOption), !parser.isSet(noPluginsOption));
    window.show();

    // 让首帧布局/绘制先完成，再写就绪标记（P1 口径：进程起到窗口可交互）。
    QApplication::processEvents();

    if (parser.isSet(probeOption)) {
        const QString path = parser.value(probeOption);
        QFile file(path);
        if (file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            QTextStream stream(&file);
            stream.setCodec("UTF-8");
            stream << "ready " << QDateTime::currentMSecsSinceEpoch() << '\n';
        }
    }

    // 延后加载插件与会话，先让窗口出现（P1）。
    QTimer::singleShot(0, &window, &quillpad::MainWindow::initializeAfterShow);
    return app.exec();
}

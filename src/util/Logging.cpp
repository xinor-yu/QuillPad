#include "Logging.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QMutex>
#include <QMutexLocker>
#include <QStandardPaths>
#include <QTextStream>

#include <cstdio>

namespace quillpad {
namespace util {

namespace {
QMutex g_mutex;
QString g_logPath;
bool g_installed = false;
constexpr qint64 kMaxLogBytes = 5LL * 1024 * 1024;

QString logPathLocked()
{
    if (!g_logPath.isEmpty())
        return g_logPath;
    QString dir = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    if (dir.isEmpty())
        dir = QDir::tempPath() + QStringLiteral("/QuillPad");
    dir += QStringLiteral("/logs");
    QDir().mkpath(dir);
    g_logPath = dir + QStringLiteral("/app.log");
    return g_logPath;
}

void rotateIfNeeded(const QString &path)
{
    const QFileInfo info(path);
    if (info.exists() && info.size() > kMaxLogBytes) {
        const QString old = path + QStringLiteral(".1");
        QFile::remove(old);
        QFile::rename(path, old);
    }
}

void messageHandler(QtMsgType type, const QMessageLogContext &context, const QString &message)
{
    const char *level = "INFO";
    switch (type) {
    case QtDebugMsg:    level = "DEBUG"; break;
    case QtInfoMsg:     level = "INFO";  break;
    case QtWarningMsg:  level = "WARN";  break;
    case QtCriticalMsg: level = "ERROR"; break;
    case QtFatalMsg:    level = "FATAL"; break;
    }

    const QString line = QStringLiteral("[%1] [%2] %3%4")
                             .arg(QDateTime::currentDateTime().toString(Qt::ISODateWithMs),
                                  QString::fromLatin1(level), message,
                                  context.file ? QStringLiteral(" (%1:%2)").arg(QString::fromUtf8(context.file)).arg(context.line)
                                               : QString());

    {
        QMutexLocker locker(&g_mutex);
        const QString path = logPathLocked();
        rotateIfNeeded(path);
        QFile file(path);
        if (file.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text)) {
            QTextStream stream(&file);
            stream.setCodec("UTF-8");
            stream << line << '\n';
        }
    }

    if (type == QtFatalMsg) {
        std::fputs(qPrintable(line), stderr);
        std::fputc('\n', stderr);
        std::abort();
    }
}
} // namespace

void installLogging()
{
    if (g_installed)
        return;
    g_installed = true;
    qInstallMessageHandler(messageHandler);
}

QString logFilePath()
{
    QMutexLocker locker(&g_mutex);
    return logPathLocked();
}

} // namespace util
} // namespace quillpad

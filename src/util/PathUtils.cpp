#include "PathUtils.h"

#include <QFileInfo>

namespace quillpad {
namespace util {

QString fileErrorMessage(const QString &path, QFileDevice::FileError error, const QString &fallback)
{
    QString reason;
    switch (error) {
    case QFileDevice::OpenError:
        // Qt 5 的 FileError 没有 FileNotFound（Qt 6 才有），用存在性区分。
        reason = (!path.isEmpty() && !QFileInfo::exists(path))
                     ? QStringLiteral("文件不存在或已被移动")
                     : QStringLiteral("无法打开文件（可能被其他程序独占占用）");
        break;
    case QFileDevice::ReadError:
        reason = QStringLiteral("读取失败（磁盘错误或文件已被截断）");
        break;
    case QFileDevice::WriteError:
        reason = QStringLiteral("写入失败（磁盘可能已满或为只读介质）");
        break;
    case QFileDevice::ResourceError:
        reason = QStringLiteral("系统资源不足");
        break;
    case QFileDevice::PermissionsError:
        reason = QStringLiteral("权限不足，无法写入");
        break;
    case QFileDevice::ResizeError:
        reason = QStringLiteral("调整文件大小失败");
        break;
    case QFileDevice::TimeOutError:
        reason = QStringLiteral("操作超时（网络盘或设备无响应）");
        break;
    case QFileDevice::FatalError:
        reason = QStringLiteral("发生致命 I/O 错误");
        break;
    default:
        reason = fallback.isEmpty() ? QStringLiteral("未知文件错误") : fallback;
        break;
    }
    if (path.isEmpty())
        return reason;
    return QStringLiteral("%1：%2").arg(reason, QFileInfo(path).fileName());
}

QString elidedPath(const QString &path, int maxChars)
{
    if (path.size() <= maxChars || maxChars < 8)
        return path;
    const QString fileName = QFileInfo(path).fileName();
    if (fileName.size() + 4 >= maxChars)
        return QStringLiteral("…") + fileName.right(maxChars - 1);
    const QString head = path.left(maxChars - fileName.size() - 4);
    return head + QStringLiteral("…\\") + fileName;
}

QString syntaxKindForFile(const QString &path)
{
    const QString suffix = QFileInfo(path).suffix().toLower();
    if (suffix == QLatin1String("json") || suffix == QLatin1String("jsonc"))
        return QStringLiteral("json");
    if (suffix == QLatin1String("md") || suffix == QLatin1String("markdown")
        || suffix == QLatin1String("mdown") || suffix == QLatin1String("mkd"))
        return QStringLiteral("markdown");
    if (suffix == QLatin1String("cpp") || suffix == QLatin1String("cc")
        || suffix == QLatin1String("cxx") || suffix == QLatin1String("c")
        || suffix == QLatin1String("h") || suffix == QLatin1String("hpp")
        || suffix == QLatin1String("hxx") || suffix == QLatin1String("inl"))
        return QStringLiteral("cpp");
    return QString();
}

bool isProbablyUrl(const QString &path)
{
    return path.startsWith(QLatin1String("http://")) || path.startsWith(QLatin1String("https://"))
            || path.startsWith(QLatin1String("ftp://"));
}

} // namespace util
} // namespace quillpad

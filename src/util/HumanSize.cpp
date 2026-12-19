#include "HumanSize.h"

namespace quillpad {
namespace util {

QString humanSize(qint64 bytes)
{
    const double kb = 1024.0;
    if (bytes < 1024)
        return QStringLiteral("%1 B").arg(bytes);
    if (bytes < 1024 * 1024)
        return QStringLiteral("%1 KB").arg(bytes / kb, 0, 'f', 1);
    if (bytes < 1024LL * 1024 * 1024)
        return QStringLiteral("%1 MB").arg(bytes / (kb * kb), 0, 'f', 2);
    return QStringLiteral("%1 GB").arg(bytes / (kb * kb * kb), 0, 'f', 2);
}

QString humanSizeInt(qint64 bytes)
{
    return humanSize(bytes);
}

} // namespace util
} // namespace quillpad

#include "BinaryDetector.h"

#include <algorithm>

namespace quillpad {

namespace {
inline bool isTextControl(char c)
{
    const unsigned char u = static_cast<unsigned char>(c);
    // 制表、换行、回车、换页、垂直制表、ESC 在纯文本里都可能合法出现，不计入"二进制控制字符"。
    return u < 0x20 && u != '\t' && u != '\n' && u != '\r' && u != '\f' && u != 0x0B && u != 0x1B;
}
} // namespace

BinaryVerdict BinaryDetector::inspect(const QByteArray &data)
{
    BinaryVerdict v;
    v.sampleSize = std::min<qint64>(data.size(), kSampleBytes);
    if (v.sampleSize <= 0)
        return v;

    const char *d = data.constData();
    const int n = static_cast<int>(v.sampleSize);
    for (int i = 0; i < n; ++i) {
        if (d[i] == '\0')
            ++v.nulCount;
        if (isTextControl(d[i]))
            ++v.controlCount;
    }
    v.controlRatio = static_cast<double>(v.controlCount) / static_cast<double>(n);

    if (v.nulCount > 0) {
        v.binary = true;
        v.reason = QStringLiteral("文件前 8 KB 含 NUL 字节（%1 个），疑似二进制文件。").arg(v.nulCount);
        return v;
    }
    if (v.controlRatio > kControlRatioLimit) {
        v.binary = true;
        v.reason = QStringLiteral("文件前 8 KB 中控制字符占 %1%，超过 30% 阈值，疑似二进制文件。")
                       .arg(v.controlRatio * 100.0, 0, 'f', 1);
        return v;
    }
    return v;
}

} // namespace quillpad

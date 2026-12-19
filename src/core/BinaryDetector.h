#pragma once

#include <QByteArray>
#include <QString>

namespace quillpad {

struct BinaryVerdict {
    bool binary = false;
    int nulCount = 0;
    int controlCount = 0;
    double controlRatio = 0.0;
    qint64 sampleSize = 0;
    QString reason;   // 面向用户的中文原因（非二进制时为空）
};

// F5：前 8 KB 出现 NUL，或控制字符占比 > 30% → 疑似二进制。
class BinaryDetector {
public:
    static constexpr int kSampleBytes = 8 * 1024;
    static constexpr double kControlRatioLimit = 0.30;

    static BinaryVerdict inspect(const QByteArray &data);
};

} // namespace quillpad

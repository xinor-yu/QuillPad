#pragma once

#include "Encoding.h"

#include <QByteArray>
#include <QString>

namespace quillpad {

struct EncodingVerdict {
    TextEncoding encoding = TextEncoding::Unknown;
    bool hadBom = false;
    int bomLength = 0;
    bool valid = false;
    QString reason;   // 判定依据（面向日志/状态栏提示）
};

// 编码探测：BOM 优先 → 严格 UTF-8 → GB18030 → Unknown。
// 纯函数，不读文件，可单测。
class EncodingDetector {
public:
    static EncodingVerdict detect(const QByteArray &data);

    // 严格 UTF-8：拒绝过长编码、代理区码点、>U+10FFFF、截断序列、孤立续字节。
    static bool isValidUtf8(const QByteArray &data, QString *why = nullptr);
    static bool isValidGb18030(const QByteArray &data);
    static bool isAllAscii(const QByteArray &data);
};

} // namespace quillpad

#include "EncodingDetector.h"

#include "CodecUtil.h"

namespace quillpad {

namespace {
inline unsigned char uc(char c) { return static_cast<unsigned char>(c); }
} // namespace

bool EncodingDetector::isAllAscii(const QByteArray &data)
{
    const unsigned char *p = reinterpret_cast<const unsigned char *>(data.constData());
    for (int i = 0; i < data.size(); ++i) {
        if (p[i] > 0x7F)
            return false;
    }
    return true;
}

bool EncodingDetector::isValidUtf8(const QByteArray &data, QString *why)
{
    const unsigned char *p = reinterpret_cast<const unsigned char *>(data.constData());
    const int n = data.size();
    int i = 0;
    while (i < n) {
        const unsigned char b = p[i];
        if (b < 0x80) {
            ++i;
            continue;
        }

        int extra = 0;
        unsigned int cp = 0;
        unsigned int minCp = 0;
        if (b >= 0xC2 && b <= 0xDF) {          // 2 字节；0xC0/0xC1 必为过长编码
            extra = 1;
            cp = b & 0x1F;
            minCp = 0x80;
        } else if (b >= 0xE0 && b <= 0xEF) {   // 3 字节
            extra = 2;
            cp = b & 0x0F;
            minCp = 0x800;
        } else if (b >= 0xF0 && b <= 0xF4) {   // 4 字节
            extra = 3;
            cp = b & 0x07;
            minCp = 0x10000;
        } else {
            if (why) *why = QStringLiteral("非法 UTF-8 起始字节 0x%1（偏移 %2）").arg(b, 2, 16, QLatin1Char('0')).arg(i);
            return false;
        }

        if (i + extra >= n) {
            if (why) *why = QStringLiteral("UTF-8 序列被截断（偏移 %1）").arg(i);
            return false;
        }
        for (int k = 1; k <= extra; ++k) {
            const unsigned char c = p[i + k];
            if ((c & 0xC0) != 0x80) {
                if (why) *why = QStringLiteral("UTF-8 续字节非法（偏移 %1）").arg(i + k);
                return false;
            }
            cp = (cp << 6) | (c & 0x3F);
        }

        if (cp < minCp) {
            if (why) *why = QStringLiteral("UTF-8 过长编码（偏移 %1）").arg(i);
            return false;
        }
        if (cp > 0x10FFFF) {
            if (why) *why = QStringLiteral("UTF-8 码点越界（偏移 %1）").arg(i);
            return false;
        }
        if (cp >= 0xD800 && cp <= 0xDFFF) {
            if (why) *why = QStringLiteral("UTF-8 含代理区码点（偏移 %1）").arg(i);
            return false;
        }
        i += extra + 1;
    }
    return true;
}

bool EncodingDetector::isValidGb18030(const QByteArray &data)
{
    // 先做字节结构校验（GB18030 文法），再交给编解码器做映射校验。
    const unsigned char *p = reinterpret_cast<const unsigned char *>(data.constData());
    const int n = data.size();
    int i = 0;
    while (i < n) {
        const unsigned char b1 = p[i];
        if (b1 <= 0x7F) {          // 单字节
            ++i;
            continue;
        }
        if (b1 == 0x80 || b1 == 0xFF) {
            return false;          // GB18030 中 0x80 / 0xFF 无定义
        }
        if (i + 1 >= n)
            return false;
        const unsigned char b2 = p[i + 1];
        if ((b2 >= 0x40 && b2 <= 0x7E) || (b2 >= 0x80 && b2 <= 0xFE)) {
            i += 2;                // 双字节
            continue;
        }
        if (b2 >= 0x30 && b2 <= 0x39) {
            if (i + 3 >= n)
                return false;
            const unsigned char b3 = p[i + 2];
            const unsigned char b4 = p[i + 3];
            if (b3 >= 0x81 && b3 <= 0xFE && b4 >= 0x30 && b4 <= 0x39) {
                i += 4;            // 四字节
                continue;
            }
        }
        return false;
    }

    // 映射校验：能完整解码（无非法/剩余字节）。
    QString decoded;
    return codecutil::decodeBytes(data, TextEncoding::Gb18030, &decoded);
}

EncodingVerdict EncodingDetector::detect(const QByteArray &data)
{
    EncodingVerdict v;
    v.bomLength = codecutil::bomLength(data, &v.encoding);
    if (v.bomLength > 0) {
        v.hadBom = true;
        QString decoded;
        QString error;
        if (codecutil::decodeBytes(data, v.encoding, &decoded, &error)) {
            v.valid = true;
            v.reason = QStringLiteral("检测到 BOM（%1）").arg(encodingBomBytesHex(v.encoding));
            return v;
        }
        const QString bomName = encodingDisplayName(v.encoding);
        v.encoding = TextEncoding::Unknown;
        v.reason = QStringLiteral("存在 BOM，但正文按 %1 解码失败：%2").arg(bomName, error);
        return v;
    }

    if (isAllAscii(data)) {
        v.encoding = TextEncoding::Utf8;
        v.valid = true;
        v.reason = QStringLiteral("全 ASCII，按 UTF-8（无 BOM）处理");
        return v;
    }

    QString why;
    if (isValidUtf8(data, &why)) {
        v.encoding = TextEncoding::Utf8;
        v.valid = true;
        v.reason = QStringLiteral("严格 UTF-8 校验通过");
        return v;
    }

    if (isValidGb18030(data)) {
        v.encoding = TextEncoding::Gb18030;
        v.valid = true;
        v.reason = QStringLiteral("非 UTF-8（%1），GB18030 解码校验通过").arg(why);
        return v;
    }

    v.encoding = TextEncoding::Unknown;
    v.valid = false;
    v.reason = QStringLiteral("严格 UTF-8 与 GB18030 校验均失败：%1").arg(why);
    return v;
}

} // namespace quillpad

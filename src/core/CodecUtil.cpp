#include "CodecUtil.h"

#include <QTextCodec>
#include <QVector>

namespace quillpad {
namespace codecutil {

QTextCodec *codecFor(TextEncoding encoding)
{
    switch (encoding) {
    case TextEncoding::Utf8:
    case TextEncoding::Utf8Bom:
        return QTextCodec::codecForName("UTF-8");
    case TextEncoding::Utf16LE:
        return QTextCodec::codecForName("UTF-16LE");
    case TextEncoding::Utf16BE:
        return QTextCodec::codecForName("UTF-16BE");
    case TextEncoding::Gb18030:
        return QTextCodec::codecForName("GB18030");
    case TextEncoding::Latin1:
        return QTextCodec::codecForName("ISO-8859-1");
    case TextEncoding::Unknown:
        break;
    }
    return nullptr;
}

QByteArray bomFor(TextEncoding encoding)
{
    switch (encoding) {
    case TextEncoding::Utf8Bom:
        return QByteArray("\xEF\xBB\xBF", 3);
    case TextEncoding::Utf16LE:
        return QByteArray("\xFF\xFE", 2);
    case TextEncoding::Utf16BE:
        return QByteArray("\xFE\xFF", 2);
    default:
        break;
    }
    return QByteArray();
}

int bomLength(const QByteArray &data, TextEncoding *encoding)
{
    if (data.size() >= 3 && static_cast<unsigned char>(data[0]) == 0xEF
        && static_cast<unsigned char>(data[1]) == 0xBB && static_cast<unsigned char>(data[2]) == 0xBF) {
        if (encoding) *encoding = TextEncoding::Utf8Bom;
        return 3;
    }
    if (data.size() >= 2) {
        const unsigned char b0 = static_cast<unsigned char>(data[0]);
        const unsigned char b1 = static_cast<unsigned char>(data[1]);
        if (b0 == 0xFF && b1 == 0xFE) {
            if (encoding) *encoding = TextEncoding::Utf16LE;
            return 2;
        }
        if (b0 == 0xFE && b1 == 0xFF) {
            if (encoding) *encoding = TextEncoding::Utf16BE;
            return 2;
        }
    }
    return 0;
}

bool decodeBytes(const QByteArray &data, TextEncoding encoding, QString *out, QString *error)
{
    QTextCodec *codec = codecFor(encoding);
    if (!codec) {
        if (error) *error = QStringLiteral("不支持的编码：%1").arg(encodingDisplayName(encoding));
        return false;
    }

    int skip = 0;
    const int detected = bomLength(data);
    if (detected > 0) {
        // 仅在 BOM 与目标编码匹配（或目标为 UTF-8/UTF-8 BOM）时跳过，避免误吞正文。
        TextEncoding bomEnc = TextEncoding::Unknown;
        bomLength(data, &bomEnc);
        const bool sameFamily = (encoding == bomEnc)
                || (encoding == TextEncoding::Utf8 && bomEnc == TextEncoding::Utf8Bom);
        if (sameFamily)
            skip = detected;
    }

    QTextCodec::ConverterState state;
    state.flags = QTextCodec::IgnoreHeader;   // BOM 由本层显式处理
    const QString text = codec->toUnicode(data.constData() + skip, data.size() - skip, &state);
    if (state.invalidChars > 0 || state.remainingChars > 0) {
        if (error) {
            *error = QStringLiteral("按 %1 解码失败（%2 处非法字节）。")
                         .arg(encodingDisplayName(encoding))
                         .arg(state.invalidChars + (state.remainingChars > 0 ? 1 : 0));
        }
        return false;
    }
    if (out) *out = text;
    return true;
}

bool encodeText(const QString &text, TextEncoding encoding, QByteArray *out, QString *error)
{
    QTextCodec *codec = codecFor(encoding);
    if (!codec) {
        if (error) *error = QStringLiteral("不支持的编码：%1").arg(encodingDisplayName(encoding));
        return false;
    }
    QTextCodec::ConverterState state;
    // 关键：Qt 的 UTF-8 / UTF-16 编码器默认会自行写入 BOM。BOM 必须由
    // DocumentCodec 根据 hadBom 精确控制，否则"原样保存"会凭空多出 BOM。
    state.flags = QTextCodec::IgnoreHeader;
    const QByteArray bytes = codec->fromUnicode(text.constData(), text.size(), &state);
    if (state.invalidChars > 0) {
        if (error) {
            *error = QStringLiteral("有 %1 个字符无法用 %2 表示。")
                         .arg(state.invalidChars)
                         .arg(encodingDisplayName(encoding));
        }
        return false;
    }
    if (out) *out = bytes;
    return true;
}

bool canEncode(const QString &text, TextEncoding encoding)
{
    switch (encoding) {
    case TextEncoding::Utf8:
    case TextEncoding::Utf8Bom:
    case TextEncoding::Utf16LE:
    case TextEncoding::Utf16BE:
        return true;
    case TextEncoding::Latin1: {
        QTextCodec *codec = codecFor(encoding);
        return codec && codec->canEncode(text);
    }
    case TextEncoding::Gb18030: {
        QTextCodec *codec = codecFor(encoding);
        if (!codec || !codec->canEncode(text))
            return false;
        QByteArray encoded;
        QString decoded;
        if (!encodeText(text, encoding, &encoded) || !decodeBytes(encoded, encoding, &decoded))
            return false;
        return decoded == text;
    }
    case TextEncoding::Unknown:
        break;
    }
    return false;
}

} // namespace codecutil
} // namespace quillpad

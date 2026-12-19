#include "Encoding.h"

namespace quillpad {

QString encodingDisplayName(TextEncoding encoding)
{
    switch (encoding) {
    case TextEncoding::Utf8:     return QStringLiteral("UTF-8");
    case TextEncoding::Utf8Bom:  return QStringLiteral("UTF-8 BOM");
    case TextEncoding::Utf16LE:  return QStringLiteral("UTF-16 LE");
    case TextEncoding::Utf16BE:  return QStringLiteral("UTF-16 BE");
    case TextEncoding::Gb18030:  return QStringLiteral("GB18030");
    case TextEncoding::Latin1:   return QStringLiteral("Latin-1");
    case TextEncoding::Unknown:  break;
    }
    return QStringLiteral("未知编码");
}

QString encodingShortId(TextEncoding encoding)
{
    switch (encoding) {
    case TextEncoding::Utf8:     return QStringLiteral("utf-8");
    case TextEncoding::Utf8Bom:  return QStringLiteral("utf-8-bom");
    case TextEncoding::Utf16LE:  return QStringLiteral("utf-16le");
    case TextEncoding::Utf16BE:  return QStringLiteral("utf-16be");
    case TextEncoding::Gb18030:  return QStringLiteral("gb18030");
    case TextEncoding::Latin1:   return QStringLiteral("latin1");
    case TextEncoding::Unknown:  break;
    }
    return QStringLiteral("unknown");
}

TextEncoding encodingFromShortId(const QString &id, bool *ok)
{
    const QString v = id.trimmed().toLower();
    if (ok) *ok = true;
    if (v == QLatin1String("utf-8") || v == QLatin1String("utf8"))          return TextEncoding::Utf8;
    if (v == QLatin1String("utf-8-bom") || v == QLatin1String("utf8bom"))   return TextEncoding::Utf8Bom;
    if (v == QLatin1String("utf-16le") || v == QLatin1String("utf16le"))    return TextEncoding::Utf16LE;
    if (v == QLatin1String("utf-16be") || v == QLatin1String("utf16be"))    return TextEncoding::Utf16BE;
    if (v == QLatin1String("gb18030") || v == QLatin1String("gbk"))         return TextEncoding::Gb18030;
    if (v == QLatin1String("latin1") || v == QLatin1String("iso-8859-1"))   return TextEncoding::Latin1;
    if (ok) *ok = false;
    return TextEncoding::Unknown;
}

bool encodingIsUtf16(TextEncoding encoding)
{
    return encoding == TextEncoding::Utf16LE || encoding == TextEncoding::Utf16BE;
}

bool encodingHasBom(TextEncoding encoding)
{
    return encoding == TextEncoding::Utf8Bom || encoding == TextEncoding::Utf16LE
            || encoding == TextEncoding::Utf16BE;
}

QString encodingBomBytesHex(TextEncoding encoding)
{
    switch (encoding) {
    case TextEncoding::Utf8Bom:  return QStringLiteral("EF BB BF");
    case TextEncoding::Utf16LE:  return QStringLiteral("FF FE");
    case TextEncoding::Utf16BE:  return QStringLiteral("FE FF");
    default:                     break;
    }
    return QString();
}

} // namespace quillpad

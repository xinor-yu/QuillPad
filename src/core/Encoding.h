#pragma once

#include <QString>

namespace quillpad {

// 文档编码。Utf8 与 Utf8Bom 分开表示，便于状态栏/菜单精确显示与保存时还原 BOM。
enum class TextEncoding {
    Utf8 = 0,
    Utf8Bom,
    Utf16LE,
    Utf16BE,
    Gb18030,
    Latin1,
    Unknown
};

QString encodingDisplayName(TextEncoding encoding);       // "UTF-8 BOM" 等
QString encodingShortId(TextEncoding encoding);           // 稳定短标识（设置持久化用）
TextEncoding encodingFromShortId(const QString &id, bool *ok = nullptr);

bool encodingIsUtf16(TextEncoding encoding);
bool encodingHasBom(TextEncoding encoding);               // 该编码的默认/必然 BOM 语义
QString encodingBomBytesHex(TextEncoding encoding);       // 调试/日志用，无 BOM 返回空串

} // namespace quillpad

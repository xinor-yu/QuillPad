#pragma once

#include <QString>

namespace quillpad {

// md4c C 接口封装：Markdown → HTML 片段。
// 安全边界：预览只读，不回流缓冲区；关闭原始 HTML（MD_FLAG_NOHTML），避免注入。
class Md4cBridge
{
public:
    static QString toHtml(const QString &markdown);

    // zoomPercent 用于预览整体等比缩放（50–300，非法值按边界 clamp）；
    // 默认 100 与旧行为一致，旧调用点无需修改。
    static QString cssForTheme(bool dark, int zoomPercent = 100);
    static QString wrapDocument(const QString &bodyHtml, bool dark, int zoomPercent = 100);
};

} // namespace quillpad

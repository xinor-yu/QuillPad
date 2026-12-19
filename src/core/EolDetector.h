#pragma once

#include <QByteArray>
#include <QString>

namespace quillpad {

enum class EolStyle {
    Lf = 0,   // \n    Unix / macOS 10+
    Crlf,     // \r\n  Windows
    Cr,       // \r    classic Mac
    Mixed,    // 多种并存（状态栏常亮，首次保存前确认）
    None      // 无换行符
};

struct EolStats {
    int crlf = 0;
    int lf = 0;
    int cr = 0;

    int total() const { return crlf + lf + cr; }
    int kindCount() const { return (crlf > 0 ? 1 : 0) + (lf > 0 ? 1 : 0) + (cr > 0 ? 1 : 0); }
    bool isMixed() const { return kindCount() > 1; }
    EolStyle dominant() const;
};

// 纯函数：换行探测与重建。不依赖 UI，可单测。
class EolDetector {
public:
    static EolStats scan(const QByteArray &bytes);
    static EolStats scan(const QString &text);

    static EolStyle dominant(const QByteArray &bytes);
    static EolStyle dominant(const QString &text);

    // 把内部统一使用 \n 的文本重建为指定换行；Mixed/None 按 LF 处理（调用方须先解析）。
    static QString toEol(const QString &lfText, EolStyle style);
    static QByteArray toBytes(const QString &lfText, const QByteArray &eol);

    static QString displayName(EolStyle style);  // "CRLF（Windows）"
    static QString shortName(EolStyle style);    // "CRLF"
    static EolStyle fromShortName(const QString &name, bool *ok = nullptr);
    static QByteArray eolBytes(EolStyle style);  // "\r\n" / "\n" / "\r"
};

} // namespace quillpad

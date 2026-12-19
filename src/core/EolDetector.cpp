#include "EolDetector.h"

namespace quillpad {

EolStyle EolStats::dominant() const
{
    if (total() == 0)
        return EolStyle::None;
    if (isMixed()) {
        // 混合文件仍给出"主导型"，用于首次保存时统一：取数量最多者，平局按 CRLF > LF > CR。
        if (crlf >= lf && crlf >= cr)
            return EolStyle::Crlf;
        if (lf >= cr)
            return EolStyle::Lf;
        return EolStyle::Cr;
    }
    if (crlf > 0)
        return EolStyle::Crlf;
    if (lf > 0)
        return EolStyle::Lf;
    return EolStyle::Cr;
}

EolStats EolDetector::scan(const QByteArray &bytes)
{
    EolStats stats;
    const char *d = bytes.constData();
    const int n = bytes.size();
    for (int i = 0; i < n; ++i) {
        const char c = d[i];
        if (c == '\r') {
            if (i + 1 < n && d[i + 1] == '\n') {
                ++stats.crlf;
                ++i;
            } else {
                ++stats.cr;
            }
        } else if (c == '\n') {
            ++stats.lf;
        }
    }
    return stats;
}

EolStats EolDetector::scan(const QString &text)
{
    EolStats stats;
    const int n = text.size();
    for (int i = 0; i < n; ++i) {
        const QChar c = text.at(i);
        if (c == QLatin1Char('\r')) {
            if (i + 1 < n && text.at(i + 1) == QLatin1Char('\n')) {
                ++stats.crlf;
                ++i;
            } else {
                ++stats.cr;
            }
        } else if (c == QLatin1Char('\n')) {
            ++stats.lf;
        }
    }
    return stats;
}

EolStyle EolDetector::dominant(const QByteArray &bytes)
{
    return scan(bytes).dominant();
}

EolStyle EolDetector::dominant(const QString &text)
{
    return scan(text).dominant();
}

QString EolDetector::toEol(const QString &lfText, EolStyle style)
{
    const QByteArray eol = eolBytes(style);
    if (eol == QByteArrayLiteral("\n"))
        return lfText;

    const QString eolString = QString::fromLatin1(eol);
    QString out;
    out.reserve(lfText.size() + lfText.size() / 16);
    const QChar cr = QLatin1Char('\r');
    for (int i = 0; i < lfText.size(); ++i) {
        const QChar c = lfText.at(i);
        if (c == cr) {
            // 防御：文本里若残留 \r\n / 单个 \r，先归一，避免生成 \r\r\n。
            if (i + 1 < lfText.size() && lfText.at(i + 1) == QLatin1Char('\n'))
                ++i;
            out += eolString;
        } else if (c == QLatin1Char('\n')) {
            out += eolString;
        } else {
            out += c;
        }
    }
    return out;
}

QByteArray EolDetector::toBytes(const QString &lfText, const QByteArray &eol)
{
    QByteArray out;
    out.reserve(lfText.size() + lfText.size() / 16);
    for (int i = 0; i < lfText.size(); ++i) {
        const QChar c = lfText.at(i);
        if (c == QLatin1Char('\r')) {
            if (i + 1 < lfText.size() && lfText.at(i + 1) == QLatin1Char('\n'))
                ++i;
            out += eol;
        } else if (c == QLatin1Char('\n')) {
            out += eol;
        } else {
            out += c.toLatin1();
        }
    }
    return out;
}

QString EolDetector::displayName(EolStyle style)
{
    switch (style) {
    case EolStyle::Lf:    return QStringLiteral("LF（Unix）");
    case EolStyle::Crlf:  return QStringLiteral("CRLF（Windows）");
    case EolStyle::Cr:    return QStringLiteral("CR（Mac 经典）");
    case EolStyle::Mixed: return QStringLiteral("混合换行");
    case EolStyle::None:  return QStringLiteral("无换行");
    }
    return QStringLiteral("未知");
}

QString EolDetector::shortName(EolStyle style)
{
    switch (style) {
    case EolStyle::Lf:    return QStringLiteral("LF");
    case EolStyle::Crlf:  return QStringLiteral("CRLF");
    case EolStyle::Cr:    return QStringLiteral("CR");
    case EolStyle::Mixed: return QStringLiteral("混合");
    case EolStyle::None:  return QStringLiteral("无");
    }
    return QStringLiteral("?");
}

EolStyle EolDetector::fromShortName(const QString &name, bool *ok)
{
    const QString v = name.trimmed().toUpper();
    if (ok) *ok = true;
    if (v == QLatin1String("LF"))   return EolStyle::Lf;
    if (v == QLatin1String("CRLF")) return EolStyle::Crlf;
    if (v == QLatin1String("CR"))   return EolStyle::Cr;
    if (v == QLatin1String("MIXED")) return EolStyle::Mixed;
    if (ok) *ok = false;
    return EolStyle::Lf;
}

QByteArray EolDetector::eolBytes(EolStyle style)
{
    switch (style) {
    case EolStyle::Crlf: return QByteArrayLiteral("\r\n");
    case EolStyle::Cr:   return QByteArrayLiteral("\r");
    default:             return QByteArrayLiteral("\n");
    }
}

} // namespace quillpad

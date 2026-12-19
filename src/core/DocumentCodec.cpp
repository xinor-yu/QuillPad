#include "DocumentCodec.h"

#include "BinaryDetector.h"
#include "CodecUtil.h"
#include "EncodingDetector.h"
#include "LargeFilePolicy.h"

#include "../util/PathUtils.h"

#include <QFile>
#include <QFileInfo>
#include <QSaveFile>

namespace quillpad {

DocumentCodec::DocumentCodec()
{
#ifdef Q_OS_WIN
    m_dominantEol = EolStyle::Crlf;
#else
    m_dominantEol = EolStyle::Lf;
#endif
}

QString DocumentCodec::normalizeToLf(const QString &text)
{
    if (!text.contains(QLatin1Char('\r')))
        return text;
    QString out;
    out.reserve(text.size());
    for (int i = 0; i < text.size(); ++i) {
        const QChar c = text.at(i);
        if (c == QLatin1Char('\r')) {
            if (i + 1 < text.size() && text.at(i + 1) == QLatin1Char('\n'))
                ++i;
            out.append(QLatin1Char('\n'));
        } else {
            out.append(c);
        }
    }
    return out;
}

bool DocumentCodec::loadFromBytes(const QByteArray &bytes, const QString &path, QString *error)
{
    m_originalBytes = bytes;
    m_path = path;
    m_dirty = false;
    m_text.clear();
    m_openNote.clear();
    m_binaryReason.clear();
    m_unknownEncoding = false;

    const BinaryVerdict binaryVerdict = BinaryDetector::inspect(bytes);
    m_binary = binaryVerdict.binary;
    m_binaryReason = binaryVerdict.reason;
    m_large = LargeFilePolicy::isTooLarge(bytes.size());

    const EncodingVerdict verdict = EncodingDetector::detect(bytes);
    m_encoding = verdict.encoding;
    m_hadBom = verdict.hadBom;

    QString decoded;
    if (verdict.valid && codecutil::decodeBytes(bytes, verdict.encoding, &decoded)) {
        m_text = normalizeToLf(decoded);
        m_eolStats = EolDetector::scan(decoded);
    } else {
        // 编码无法确定：用 Latin-1 保底显示（单字节 1:1，可逆、不丢字节），并只读。
        m_unknownEncoding = true;
        m_encoding = TextEncoding::Latin1;
        m_hadBom = false;
        decoded = QString::fromLatin1(bytes);
        m_text = normalizeToLf(decoded);
        m_eolStats = EolDetector::scan(decoded);
        if (error)
            *error = verdict.reason;
    }

    m_dominantEol = m_eolStats.dominant();
    if (m_dominantEol == EolStyle::None)
        m_dominantEol = EolStyle::Lf;

    QStringList notes;
    if (m_binary)
        notes << m_binaryReason;
    if (m_unknownEncoding)
        notes << QStringLiteral("无法确定编码（%1），已按 Latin-1 只读打开。").arg(verdict.reason);
    if (m_large)
        notes << LargeFilePolicy::tooLargeReason(bytes.size());
    m_openNote = notes.join(QLatin1Char('\n'));

    return true;
}

bool DocumentCodec::loadFromFile(const QString &path, QString *error)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        if (error)
            *error = util::fileErrorMessage(path, file.error(), file.errorString());
        return false;
    }
    const QByteArray bytes = file.readAll();
    if (file.error() != QFileDevice::NoError) {
        if (error)
            *error = util::fileErrorMessage(path, file.error(), file.errorString());
        return false;
    }
    file.close();
    return loadFromBytes(bytes, path, error);
}

bool DocumentCodec::buildSaveBytes(const QString &currentText, QByteArray *out, QString *error) const
{
    const QString normalized = normalizeToLf(currentText);
    EolStyle eol = m_dominantEol;
    if (eol == EolStyle::Mixed || eol == EolStyle::None)
        eol = EolStyle::Lf;

    const QString withEol = EolDetector::toEol(normalized, eol);

    // 编码能力校验（含 GB18030 的 encode→decode 回环）。必须在真正编码前拦下
    // "编码器报告成功、但解码回不来"的字符，避免静默损坏用户文件。
    if (!codecutil::canEncode(withEol, m_encoding)) {
        if (error) {
            *error = QStringLiteral("有字符无法用 %1 无损表示，请改用 UTF-8 保存。")
                         .arg(encodingDisplayName(m_encoding));
        }
        return false;
    }

    QByteArray body;
    if (!codecutil::encodeText(withEol, m_encoding, &body, error))
        return false;

    if (m_hadBom || m_encoding == TextEncoding::Utf8Bom) {
        const QByteArray bom = codecutil::bomFor(m_encoding == TextEncoding::Utf8
                                                 ? TextEncoding::Utf8Bom : m_encoding);
        if (!bom.isEmpty())
            body.prepend(bom);
    }
    if (out) *out = body;
    return true;
}

QByteArray DocumentCodec::encodeCurrentText(QString *error) const
{
    QByteArray bytes;
    if (!buildSaveBytes(m_text, &bytes, error))
        return QByteArray();
    return bytes;
}

bool DocumentCodec::saveToFile(const QString &path, const QString &currentText, QString *error)
{
    const QString normalized = normalizeToLf(currentText);
    // 防御：即使 UI 的 dirty 标记因故未同步，只要正文与原文本不同就按修改处理，
    // 绝不把旧字节写入用户以为已保存的新内容。
    const bool contentChanged = (normalized != m_text);

    QByteArray bytes;
    if (m_dirty || contentChanged) {
        QString encodeError;
        if (!buildSaveBytes(currentText, &bytes, &encodeError)) {
            if (error)
                *error = encodeError;
            return false;
        }
    } else {
        bytes = m_originalBytes;   // 结构性保证：未修改 = 原始字节一模一样
    }

    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        if (error)
            *error = util::fileErrorMessage(path, file.error(), file.errorString());
        return false;
    }
    const qint64 written = file.write(bytes);
    if (written != bytes.size()) {
        file.cancelWriting();
        if (error)
            *error = util::fileErrorMessage(path, file.error(), file.errorString());
        return false;
    }
    if (!file.commit()) {
        if (error)
            *error = util::fileErrorMessage(path, file.error(), file.errorString());
        return false;
    }

    m_path = path;
    m_originalBytes = bytes;
    m_text = normalized;
    m_dirty = false;
    return true;
}

bool DocumentCodec::saveToFile(const QString &path, QString *error)
{
    return saveToFile(path, m_text, error);
}

void DocumentCodec::setTextQuiet(const QString &text)
{
    m_text = normalizeToLf(text);
}

void DocumentCodec::setEncoding(TextEncoding encoding)
{
    if (m_encoding == encoding)
        return;
    m_encoding = encoding;
    // UTF-8 BOM 与 UTF-16 保存时一律带 BOM，避免生成"无 BOM 的 UTF-16"这种
    // 其他编辑器无法正确识别、且会被本程序当成二进制文件的产物。
    m_hadBom = (encoding == TextEncoding::Utf8Bom) || encodingIsUtf16(encoding);
    m_dirty = true;
}

void DocumentCodec::setDominantEol(EolStyle style)
{
    if (style == EolStyle::Mixed || style == EolStyle::None)
        return;
    if (m_dominantEol == style)
        return;
    m_dominantEol = style;
    m_dirty = true;
}

bool DocumentCodec::reinterpretAs(TextEncoding encoding, QString *error)
{
    QString decoded;
    QString decodeError;
    if (!codecutil::decodeBytes(m_originalBytes, encoding, &decoded, &decodeError)) {
        if (error)
            *error = decodeError;
        return false;
    }

    m_text = normalizeToLf(decoded);
    m_eolStats = EolDetector::scan(decoded);
    m_dominantEol = m_eolStats.dominant();
    if (m_dominantEol == EolStyle::None)
        m_dominantEol = EolStyle::Lf;

    TextEncoding bomEnc = TextEncoding::Unknown;
    const int bomLen = codecutil::bomLength(m_originalBytes, &bomEnc);
    m_encoding = encoding;
    m_hadBom = bomLen > 0 && (bomEnc == encoding
                              || (encoding == TextEncoding::Utf8 && bomEnc == TextEncoding::Utf8Bom));
    m_unknownEncoding = false;
    m_openNote.clear();
    // 「重新解释」只改变解读方式：只要用户不编辑，保存仍写回原始字节，绝不改坏文件。
    m_dirty = false;
    return true;
}

void DocumentCodec::markEolUnified()
{
    const int lines = m_text.count(QLatin1Char('\n'));
    m_eolStats = EolStats();
    switch (m_dominantEol) {
    case EolStyle::Crlf: m_eolStats.crlf = lines; break;
    case EolStyle::Cr:   m_eolStats.cr = lines; break;
    default:             m_eolStats.lf = lines; break;
    }
}

QString DocumentCodec::readOnlyReason() const
{
    QStringList parts;
    if (m_binary)
        parts << (m_binaryReason.isEmpty() ? QStringLiteral("疑似二进制文件。") : m_binaryReason);
    if (m_unknownEncoding)
        parts << QStringLiteral("无法确定文本编码，已按 Latin-1 只读打开；可用「编码 → 重新解释」修正。");
    if (m_large)
        parts << LargeFilePolicy::tooLargeReason(m_originalBytes.size());
    return parts.join(QLatin1Char('\n'));
}

bool DocumentCodec::canEncodeCurrentText() const
{
    if (!m_dirty)
        return true;
    return codecutil::canEncode(normalizeToLf(m_text), m_encoding);
}

bool DocumentCodec::convertToUtf8ForSave(QString *error)
{
    if (!codecutil::canEncode(m_text, TextEncoding::Utf8)) {
        if (error)
            *error = QStringLiteral("当前文本包含无法用 UTF-8 表示的字符。");
        return false;
    }
    m_encoding = TextEncoding::Utf8;
    m_hadBom = false;
    m_dirty = true;
    return true;
}

} // namespace quillpad

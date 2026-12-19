#pragma once

#include "EolDetector.h"
#include "Encoding.h"

#include <QByteArray>
#include <QString>

namespace quillpad {

// 一个打开的文件在内存中的完整状态：原始字节快照 + 编码/BOM/EOL + 解码文本。
//
// 关键保证（"不弄坏文件"的地基）：
//   未修改时保存 -> 直接写回 originalBytes，字节 100% 一致；
//   修改后保存 -> 按 encoding + BOM + 主导换行显式重建，不依赖 QPlainTextEdit 的隐式行为。
class DocumentCodec {
public:
    DocumentCodec();

    // 打开：bytes 为文件完整内容（含 BOM）。失败（仅编码层面）也会返回可查看的 Latin-1 文本，
    // 并把 isUnknownEncoding/isBinary 置位由 UI 决定只读。error 仅用于解码层面的硬错误。
    bool loadFromBytes(const QByteArray &bytes, const QString &path = QString(), QString *error = nullptr);
    bool loadFromFile(const QString &path, QString *error = nullptr);

    // 保存：dirty 时用 currentText（可为空表示用内存文本）重建字节；否则写原始字节。
    // 使用 QSaveFile 原子落盘，失败不会破坏原文件。
    bool saveToFile(const QString &path, const QString &currentText, QString *error = nullptr);
    bool saveToFile(const QString &path, QString *error = nullptr);

    // 编码层重建（不含 BOM 之外的任何隐式处理）。
    // 成功返回 true；编码失败（字符无法表示）返回 false 并填充 error。
    bool buildSaveBytes(const QString &currentText, QByteArray *out, QString *error = nullptr) const;

    // 用于"未修改就直接写原始字节"之外的诊断：当前内存文本按设置编码后的字节。
    QByteArray encodeCurrentText(QString *error = nullptr) const;

    const QByteArray &originalBytes() const { return m_originalBytes; }
    qint64 originalSize() const { return m_originalBytes.size(); }
    QString text() const { return m_text; }
    void setTextQuiet(const QString &text);   // 同步编辑器最新内容，不改变 dirty
    void setDirty(bool dirty) { m_dirty = dirty; }
    bool isDirty() const { return m_dirty; }

    TextEncoding encoding() const { return m_encoding; }
    void setEncoding(TextEncoding encoding);  // 转换编码（保存时按新编码重建），会置 dirty
    bool reinterpretAs(TextEncoding encoding, QString *error = nullptr);  // 用新编码重新解释原始字节

    bool hadBom() const { return m_hadBom; }
    void setHadBom(bool hadBom) { m_hadBom = hadBom; }

    EolStyle dominantEol() const { return m_dominantEol; }
    void setDominantEol(EolStyle style);      // 切换换行（保存时按新换行重建），会置 dirty
    EolStyle observedEol() const { return m_eolStats.isMixed() ? EolStyle::Mixed : m_eolStats.dominant(); }
    bool isMixedEol() const { return m_eolStats.isMixed(); }
    const EolStats &eolStats() const { return m_eolStats; }

    // 保存（按主导换行统一）后调用：状态栏不再显示"混合"。
    void markEolUnified();

    bool hasTrailingNewline() const { return m_text.endsWith(QLatin1Char('\n')); }

    bool isBinary() const { return m_binary; }
    bool isLargeFile() const { return m_large; }
    bool isUnknownEncoding() const { return m_unknownEncoding; }
    QString binaryReason() const { return m_binaryReason; }
    QString openNote() const { return m_openNote; }

    // 非空表示默认只读及原因（二进制 / 编码未知 / 大文件）。
    QString readOnlyReason() const;
    bool isReadOnlyByDefault() const { return !readOnlyReason().isEmpty(); }

    QString path() const { return m_path; }
    void setPath(const QString &path) { m_path = path; }

    bool canEncodeCurrentText() const;
    // 编码冲突出口：切到 UTF-8（无 BOM）并转义，返回是否可保存。
    bool convertToUtf8ForSave(QString *error = nullptr);

    static QString normalizeToLf(const QString &text);

private:
    QByteArray m_originalBytes;
    QString m_path;
    QString m_text;                 // 内部统一 \n
    TextEncoding m_encoding = TextEncoding::Utf8;
    bool m_hadBom = false;
    EolStats m_eolStats;
    EolStyle m_dominantEol = EolStyle::Lf;
    bool m_binary = false;
    bool m_large = false;
    bool m_unknownEncoding = false;
    bool m_dirty = false;
    QString m_binaryReason;
    QString m_openNote;
};

} // namespace quillpad

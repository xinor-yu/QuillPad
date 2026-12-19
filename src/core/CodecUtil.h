#pragma once

#include "Encoding.h"

#include <QByteArray>
#include <QString>

class QTextCodec;

namespace quillpad {
namespace codecutil {

QTextCodec *codecFor(TextEncoding encoding);

// 解码：data 允许含 BOM（按 encoding 自动跳过对应 BOM）。失败时 error 给出中文原因。
bool decodeBytes(const QByteArray &data, TextEncoding encoding, QString *out, QString *error = nullptr);

// 编码（不含 BOM），失败（有字符无法表示）时返回 false。
bool encodeText(const QString &text, TextEncoding encoding, QByteArray *out, QString *error = nullptr);

// 能否无歧义、无丢失地用该编码表示 text。
// 对 GB18030 额外做 encode→decode 回环校验：Qt/系统 GB18030 对增补平面字符存在
// "编码成功但解码回不来"的情况，回环不等即视为不可编码，从结构上避免静默损坏文件。
bool canEncode(const QString &text, TextEncoding encoding);

QByteArray bomFor(TextEncoding encoding);
int bomLength(const QByteArray &data, TextEncoding *encoding = nullptr);

} // namespace codecutil
} // namespace quillpad

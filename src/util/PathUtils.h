#pragma once

#include <QFileDevice>
#include <QString>

namespace quillpad {
namespace util {

// 把 QFile 的错误码翻译成中文、结构化、可操作的提示（不抛出、不崩溃）。
QString fileErrorMessage(const QString &path, QFileDevice::FileError error, const QString &fallback);

// 中间省略的显示路径，避免长路径撑爆窗口/状态栏。
QString elidedPath(const QString &path, int maxChars = 64);

// 由文件名推断语法高亮类型："json" / "md" / "cpp" / 空。
QString syntaxKindForFile(const QString &path);

bool isProbablyUrl(const QString &path);

} // namespace util
} // namespace quillpad

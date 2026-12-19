#pragma once

#include <QString>
#include <QtGlobal>

namespace quillpad {
namespace util {

QString humanSize(qint64 bytes);          // 1024 进制，带单位
QString humanSizeInt(qint64 bytes);

} // namespace util
} // namespace quillpad

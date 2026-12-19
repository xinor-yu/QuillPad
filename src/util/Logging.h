#pragma once

#include <QString>

namespace quillpad {
namespace util {

// 安装 qInstallMessageHandler：控制台 + 轮转日志文件，保证插件/IO 异常有据可查。
void installLogging();
QString logFilePath();

} // namespace util
} // namespace quillpad

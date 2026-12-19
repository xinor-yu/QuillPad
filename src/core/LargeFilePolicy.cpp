#include "LargeFilePolicy.h"

#include "../util/HumanSize.h"

namespace quillpad {

QString LargeFilePolicy::humanSize(qint64 bytes)
{
    return util::humanSize(bytes);
}

QString LargeFilePolicy::tooLargeReason(qint64 sizeInBytes)
{
    return QStringLiteral("文件大小 %1，达到 32 MB 阈值，已按大文件模式只读打开（分块加载、关闭撤销与高亮）。")
        .arg(humanSize(sizeInBytes));
}

} // namespace quillpad

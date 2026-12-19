#pragma once

#include <QString>
#include <QtGlobal>

namespace quillpad {

// D6 / F6：≥32 MB 进入只读分块模式；阈值与批大小都是纯常量，便于单测。
class LargeFilePolicy {
public:
    static constexpr qint64 kReadOnlyThreshold = 32LL * 1024 * 1024;  // 32 MB
    static constexpr int kChunkBytes = 1024 * 1024;                   // 1 MB / 批
    static constexpr qint64 kMaxPreviewBytes = 2LL * 1024 * 1024;     // 预览关闭阈值

    static qint64 threshold() { return kReadOnlyThreshold; }
    static bool isTooLarge(qint64 sizeInBytes) { return sizeInBytes >= kReadOnlyThreshold; }
    static bool previewAllowed(qint64 sizeInBytes) { return sizeInBytes <= kMaxPreviewBytes; }

    static QString humanSize(qint64 bytes);
    static QString tooLargeReason(qint64 sizeInBytes);
};

} // namespace quillpad

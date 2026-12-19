#pragma once

#include <QString>

namespace quillpad {

enum class OpenStatus {
    Ok = 0,       // 正常可编辑
    ReadOnly,     // 只读（未知编码等）
    Binary,       // 疑似二进制，只读
    TooLarge,     // 超大文件，只读分块
    Failed        // 打开失败
};

// 结构化打开结果：UI 用它决定横幅/状态栏/是否只读，避免散落各处的 if。
struct OpenOutcome {
    OpenStatus status = OpenStatus::Failed;
    QString title;
    QString detail;

    bool isOk() const { return status == OpenStatus::Ok; }
    bool isReadOnly() const { return status != OpenStatus::Ok; }

    QString displayText() const
    {
        if (detail.isEmpty())
            return title;
        return title + QStringLiteral("：") + detail;
    }

    static OpenOutcome ok()
    {
        OpenOutcome o;
        o.status = OpenStatus::Ok;
        o.title = QStringLiteral("正常打开");
        return o;
    }
    static OpenOutcome readOnly(const QString &detail)
    {
        OpenOutcome o;
        o.status = OpenStatus::ReadOnly;
        o.title = QStringLiteral("只读打开");
        o.detail = detail;
        return o;
    }
    static OpenOutcome binary(const QString &detail)
    {
        OpenOutcome o;
        o.status = OpenStatus::Binary;
        o.title = QStringLiteral("疑似二进制文件");
        o.detail = detail;
        return o;
    }
    static OpenOutcome tooLarge(const QString &detail)
    {
        OpenOutcome o;
        o.status = OpenStatus::TooLarge;
        o.title = QStringLiteral("大文件只读模式");
        o.detail = detail;
        return o;
    }
    static OpenOutcome failed(const QString &detail)
    {
        OpenOutcome o;
        o.status = OpenStatus::Failed;
        o.title = QStringLiteral("打开失败");
        o.detail = detail;
        return o;
    }
};

} // namespace quillpad

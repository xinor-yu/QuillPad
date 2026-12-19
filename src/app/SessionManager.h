#pragma once

#include "core/SettingsStore.h"

#include <QString>
#include <QStringList>
#include <QVector>

namespace quillpad {

// 会话与最近文件：只恢复文件集合 + 光标/滚动位置，不恢复未保存修改（D14）。
class SessionManager
{
public:
    struct Entry {
        QString path;
        int cursorPosition = 0;
        int scrollValue = 0;
    };

    explicit SessionManager(SettingsStore *settings);

    void saveSession(const QVector<Entry> &entries);
    QVector<Entry> loadSession() const;
    void clearSession();

    QStringList recentFiles() const;
    void addRecentFile(const QString &path);
    void clearRecentFiles();

private:
    SettingsStore *m_settings;
};

} // namespace quillpad

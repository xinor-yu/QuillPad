#include "SessionManager.h"

namespace quillpad {

SessionManager::SessionManager(SettingsStore *settings)
    : m_settings(settings)
{
}

void SessionManager::saveSession(const QVector<Entry> &entries)
{
    QVector<SettingsStore::SessionFile> files;
    files.reserve(entries.size());
    for (const Entry &entry : entries) {
        SettingsStore::SessionFile file;
        file.path = entry.path;
        file.cursorPosition = entry.cursorPosition;
        file.scrollValue = entry.scrollValue;
        files.append(file);
    }
    m_settings->setSessionFiles(files);
}

QVector<SessionManager::Entry> SessionManager::loadSession() const
{
    QVector<Entry> entries;
    const QVector<SettingsStore::SessionFile> files = m_settings->sessionFiles();
    entries.reserve(files.size());
    for (const SettingsStore::SessionFile &file : files) {
        Entry entry;
        entry.path = file.path;
        entry.cursorPosition = file.cursorPosition;
        entry.scrollValue = file.scrollValue;
        entries.append(entry);
    }
    return entries;
}

void SessionManager::clearSession()
{
    m_settings->setSessionFiles({});
}

QStringList SessionManager::recentFiles() const
{
    return m_settings->recentFiles();
}

void SessionManager::addRecentFile(const QString &path)
{
    m_settings->addRecentFile(path);
}

void SessionManager::clearRecentFiles()
{
    m_settings->clearRecentFiles();
}

} // namespace quillpad

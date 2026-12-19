#include "SettingsStore.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSettings>

namespace quillpad {

SettingsStore::SettingsStore() = default;

QString SettingsStore::theme() const
{
    QSettings s;
    const QString v = s.value(QStringLiteral("ui/theme"), QStringLiteral("light")).toString();
    return v == QLatin1String("dark") ? v : QStringLiteral("light");
}

void SettingsStore::setTheme(const QString &theme)
{
    QSettings s;
    s.setValue(QStringLiteral("ui/theme"), theme);
}

QString SettingsStore::fontFamily() const
{
    QSettings s;
    return s.value(QStringLiteral("editor/fontFamily"), QStringLiteral("Consolas")).toString();
}

int SettingsStore::fontSize() const
{
    QSettings s;
    const int size = s.value(QStringLiteral("editor/fontSize"), 11).toInt();
    return qBound(6, size, 72);
}

void SettingsStore::setFont(const QString &family, int pointSize)
{
    QSettings s;
    s.setValue(QStringLiteral("editor/fontFamily"), family);
    s.setValue(QStringLiteral("editor/fontSize"), qBound(6, pointSize, 72));
}

bool SettingsStore::wordWrap() const
{
    QSettings s;
    return s.value(QStringLiteral("editor/wordWrap"), false).toBool();
}

void SettingsStore::setWordWrap(bool on)
{
    QSettings s;
    s.setValue(QStringLiteral("editor/wordWrap"), on);
}

bool SettingsStore::previewVisible() const
{
    QSettings s;
    return s.value(QStringLiteral("preview/visible"), false).toBool();
}

void SettingsStore::setPreviewVisible(bool on)
{
    QSettings s;
    s.setValue(QStringLiteral("preview/visible"), on);
}

int SettingsStore::previewZoom() const
{
    QSettings s;
    // 与 PreviewPane::kMinZoomPercent/kMaxZoomPercent 一致；core 层不依赖 UI。
    const int percent = s.value(QStringLiteral("preview/zoomPercent"), 100).toInt();
    return qBound(50, percent, 300);
}

void SettingsStore::setPreviewZoom(int percent)
{
    QSettings s;
    s.setValue(QStringLiteral("preview/zoomPercent"), qBound(50, percent, 300));
}

QByteArray SettingsStore::windowGeometry() const
{
    QSettings s;
    return s.value(QStringLiteral("ui/windowGeometry")).toByteArray();
}

void SettingsStore::setWindowGeometry(const QByteArray &geometry)
{
    QSettings s;
    s.setValue(QStringLiteral("ui/windowGeometry"), geometry);
}

QByteArray SettingsStore::windowState() const
{
    QSettings s;
    return s.value(QStringLiteral("ui/windowState")).toByteArray();
}

void SettingsStore::setWindowState(const QByteArray &state)
{
    QSettings s;
    s.setValue(QStringLiteral("ui/windowState"), state);
}

bool SettingsStore::windowMaximized() const
{
    QSettings s;
    return s.value(QStringLiteral("ui/windowMaximized"), false).toBool();
}

void SettingsStore::setWindowMaximized(bool maximized)
{
    QSettings s;
    s.setValue(QStringLiteral("ui/windowMaximized"), maximized);
}

QStringList SettingsStore::loadStringList(const QString &k) const
{
    QSettings s;
    return s.value(k).toStringList();
}

QStringList SettingsStore::recentFiles() const
{
    return loadStringList(QStringLiteral("files/recent"));
}

void SettingsStore::addRecentFile(const QString &path)
{
    if (path.isEmpty())
        return;
    QStringList files = recentFiles();
    files.removeAll(path);
    files.prepend(path);
    while (files.size() > kMaxRecentFiles)
        files.removeLast();

    QSettings s;
    s.setValue(QStringLiteral("files/recent"), files);
}

void SettingsStore::clearRecentFiles()
{
    QSettings s;
    s.remove(QStringLiteral("files/recent"));
}

QVector<SettingsStore::SessionFile> SettingsStore::sessionFiles() const
{
    QVector<SessionFile> result;
    QSettings s;
    const QByteArray json = s.value(QStringLiteral("session/files")).toByteArray();
    if (json.isEmpty())
        return result;

    const QJsonDocument doc = QJsonDocument::fromJson(json);
    if (!doc.isArray())
        return result;
    const QJsonArray array = doc.array();
    for (const QJsonValue &value : array) {
        const QJsonObject obj = value.toObject();
        SessionFile f;
        f.path = obj.value(QStringLiteral("path")).toString();
        f.cursorPosition = obj.value(QStringLiteral("cursor")).toInt(0);
        f.scrollValue = obj.value(QStringLiteral("scroll")).toInt(0);
        if (!f.path.isEmpty())
            result.append(f);
    }
    return result;
}

void SettingsStore::setSessionFiles(const QVector<SessionFile> &files)
{
    QJsonArray array;
    for (const SessionFile &f : files) {
        QJsonObject obj;
        obj.insert(QStringLiteral("path"), f.path);
        obj.insert(QStringLiteral("cursor"), f.cursorPosition);
        obj.insert(QStringLiteral("scroll"), f.scrollValue);
        array.append(obj);
    }
    QSettings s;
    s.setValue(QStringLiteral("session/files"), QJsonDocument(array).toJson(QJsonDocument::Compact));
}

QVariant SettingsStore::pluginValue(const QString &pluginName, const QString &k,
                                    const QVariant &defaultValue) const
{
    QSettings s;
    return s.value(QStringLiteral("plugins/%1/%2").arg(pluginName, k), defaultValue);
}

void SettingsStore::setPluginValue(const QString &pluginName, const QString &k, const QVariant &value)
{
    QSettings s;
    s.setValue(QStringLiteral("plugins/%1/%2").arg(pluginName, k), value);
}

void SettingsStore::sync()
{
    QSettings s;
    s.sync();
}

} // namespace quillpad

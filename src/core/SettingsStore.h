#pragma once

#include <QByteArray>
#include <QString>
#include <QStringList>
#include <QVariant>
#include <QVector>

namespace quillpad {

// QSettings 封装：主题 / 字体 / 最近文件 / 会话 / 窗口几何 / 插件配置。
// 会话只恢复"文件集合 + 光标 + 滚动位置"，不恢复未保存修改（D14）。
class SettingsStore {
public:
    struct SessionFile {
        QString path;
        int cursorPosition = 0;
        int scrollValue = 0;
    };

    SettingsStore();

    QString theme() const;                 // "light" / "dark"
    void setTheme(const QString &theme);

    QString fontFamily() const;
    int fontSize() const;
    void setFont(const QString &family, int pointSize);

    bool wordWrap() const;
    void setWordWrap(bool on);

    // Markdown 预览：显隐（默认隐藏，记忆上次选择）与整体缩放（50%–300%，默认 100%）。
    bool previewVisible() const;
    void setPreviewVisible(bool on);
    int previewZoom() const;
    void setPreviewZoom(int percent);

    QByteArray windowGeometry() const;
    void setWindowGeometry(const QByteArray &geometry);
    QByteArray windowState() const;
    void setWindowState(const QByteArray &state);
    bool windowMaximized() const;
    void setWindowMaximized(bool maximized);

    QStringList recentFiles() const;
    void addRecentFile(const QString &path);        // 去重、置顶、最多 10 条
    void clearRecentFiles();
    static constexpr int kMaxRecentFiles = 10;

    QVector<SessionFile> sessionFiles() const;
    void setSessionFiles(const QVector<SessionFile> &files);

    QVariant pluginValue(const QString &pluginName, const QString &key,
                         const QVariant &defaultValue = QVariant()) const;
    void setPluginValue(const QString &pluginName, const QString &key, const QVariant &value);

    void sync();

private:
    QStringList loadStringList(const QString &key) const;
};

} // namespace quillpad

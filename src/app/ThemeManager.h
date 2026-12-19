#pragma once

#include <QColor>
#include <QObject>
#include <QPalette>
#include <QString>

namespace quillpad {

class SettingsStore;

// 亮/暗两套 QSS + 调色板 + 语法配色 + 预览 CSS，切换即时生效并持久化（F14）。
class ThemeManager : public QObject
{
    Q_OBJECT

public:
    enum class Theme {
        Light = 0,
        Dark
    };

    explicit ThemeManager(SettingsStore *settings, QObject *parent = nullptr);

    void initialize();                 // 读取持久化主题并应用
    Theme currentTheme() const { return m_theme; }
    bool isDark() const { return m_theme == Theme::Dark; }

    void setTheme(Theme theme);
    void toggleTheme();

    static QString themeId(Theme theme);
    static Theme themeFromId(const QString &id);

signals:
    void themeChanged();

private:
    void apply();
    QString styleSheet(Theme theme) const;
    QPalette palette(Theme theme) const;

    SettingsStore *m_settings;
    Theme m_theme = Theme::Light;
};

} // namespace quillpad

#include "ThemeManager.h"

#include "core/SettingsStore.h"
#include "editor/SyntaxTheme.h"

#include <QApplication>
#include <QStyle>
#include <QStyleFactory>

namespace quillpad {

ThemeManager::ThemeManager(SettingsStore *settings, QObject *parent)
    : QObject(parent), m_settings(settings)
{
    m_theme = themeFromId(m_settings ? m_settings->theme() : QStringLiteral("light"));
}

void ThemeManager::initialize()
{
    // 使用 Fusion 保证暗色主题下菜单/对话框也真正变暗（Windows 原生样式不跟随 palette）。
    if (QApplication::style() && QApplication::style()->objectName().compare(
            QStringLiteral("fusion"), Qt::CaseInsensitive) != 0) {
        QApplication::setStyle(QStyleFactory::create(QStringLiteral("Fusion")));
    }
    apply();
}

void ThemeManager::setTheme(Theme theme)
{
    if (m_theme == theme)
        return;
    m_theme = theme;
    if (m_settings)
        m_settings->setTheme(themeId(theme));
    apply();
    emit themeChanged();
}

void ThemeManager::toggleTheme()
{
    setTheme(m_theme == Theme::Dark ? Theme::Light : Theme::Dark);
}

QString ThemeManager::themeId(Theme theme)
{
    return theme == Theme::Dark ? QStringLiteral("dark") : QStringLiteral("light");
}

ThemeManager::Theme ThemeManager::themeFromId(const QString &id)
{
    return id == QLatin1String("dark") ? Theme::Dark : Theme::Light;
}

void ThemeManager::apply()
{
    const bool dark = isDark();
    SyntaxTheme::setCurrent(dark ? SyntaxPalette::dark() : SyntaxPalette::light());

    qApp->setPalette(palette(m_theme));
    qApp->setStyleSheet(styleSheet(m_theme));
}

QPalette ThemeManager::palette(Theme theme) const
{
    QPalette p;
    if (theme == Theme::Light) {
        p.setColor(QPalette::Window, QColor(0xF3, 0xF3, 0xF3));
        p.setColor(QPalette::WindowText, QColor(0x1F, 0x23, 0x28));
        p.setColor(QPalette::Base, QColor(0xFF, 0xFF, 0xFF));
        p.setColor(QPalette::AlternateBase, QColor(0xF6, 0xF8, 0xFA));
        p.setColor(QPalette::Text, QColor(0x1F, 0x23, 0x28));
        p.setColor(QPalette::Button, QColor(0xF0, 0xF0, 0xF0));
        p.setColor(QPalette::ButtonText, QColor(0x1F, 0x23, 0x28));
        p.setColor(QPalette::Highlight, QColor(0x09, 0x69, 0xDA));
        p.setColor(QPalette::HighlightedText, QColor(0xFF, 0xFF, 0xFF));
        p.setColor(QPalette::ToolTipBase, QColor(0xFF, 0xFF, 0xDC));
        p.setColor(QPalette::ToolTipText, QColor(0x1F, 0x23, 0x28));
        p.setColor(QPalette::Disabled, QPalette::Text, QColor(0x8C, 0x95, 0x9F));
        p.setColor(QPalette::Disabled, QPalette::ButtonText, QColor(0x8C, 0x95, 0x9F));
        p.setColor(QPalette::Disabled, QPalette::WindowText, QColor(0x8C, 0x95, 0x9F));
    } else {
        p.setColor(QPalette::Window, QColor(0x25, 0x25, 0x26));
        p.setColor(QPalette::WindowText, QColor(0xE6, 0xE6, 0xE6));
        p.setColor(QPalette::Base, QColor(0x1E, 0x1E, 0x1E));
        p.setColor(QPalette::AlternateBase, QColor(0x2D, 0x2D, 0x30));
        p.setColor(QPalette::Text, QColor(0xD4, 0xD4, 0xD4));
        p.setColor(QPalette::Button, QColor(0x3C, 0x3C, 0x3C));
        p.setColor(QPalette::ButtonText, QColor(0xE6, 0xE6, 0xE6));
        p.setColor(QPalette::Highlight, QColor(0x26, 0x4F, 0x78));
        p.setColor(QPalette::HighlightedText, QColor(0xFF, 0xFF, 0xFF));
        p.setColor(QPalette::ToolTipBase, QColor(0x3C, 0x3C, 0x3C));
        p.setColor(QPalette::ToolTipText, QColor(0xE6, 0xE6, 0xE6));
        p.setColor(QPalette::Disabled, QPalette::Text, QColor(0x85, 0x85, 0x85));
        p.setColor(QPalette::Disabled, QPalette::ButtonText, QColor(0x85, 0x85, 0x85));
        p.setColor(QPalette::Disabled, QPalette::WindowText, QColor(0x85, 0x85, 0x85));
        p.setColor(QPalette::Link, QColor(0x4F, 0xC1, 0xFF));
        p.setColor(QPalette::BrightText, QColor(0xFF, 0x6B, 0x6B));
    }
    return p;
}

QString ThemeManager::styleSheet(Theme theme) const
{
    if (theme == Theme::Dark) {
        return QStringLiteral(R"(
QMainWindow, QDialog { background-color: #252526; color: #E6E6E6; }
QMainWindow::separator { background: #3C3C3C; width: 1px; height: 1px; }
QPlainTextEdit, QTextBrowser { background-color: #1E1E1E; color: #D4D4D4;
    selection-background-color: #264F78; selection-color: #FFFFFF; }
QTabWidget::pane { border: 1px solid #3C3C3C; top: -1px; }
QTabBar::tab { background: #2D2D30; color: #CCCCCC; padding: 6px 14px;
    border: 1px solid #3C3C3C; border-bottom: none; }
QTabBar::tab:selected { background: #1E1E1E; color: #FFFFFF; }
QTabBar::tab:hover { background: #3E3E42; }
QTabBar::close-button { image: url(:/icons/close-dark.png); background: transparent; }
QTabBar::close-button:hover { background: #4A4A4A; border-radius: 2px; }
QMenuBar { background: #2D2D30; color: #E6E6E6; }
QMenuBar::item:selected { background: #3E3E42; }
QMenu { background: #2D2D30; color: #E6E6E6; border: 1px solid #3C3C3C; }
QMenu::item:selected { background: #094771; }
QStatusBar { background: #007ACC; color: #FFFFFF; }
QStatusBar QLabel { color: #FFFFFF; background: transparent; }
QLineEdit { background: #3C3C3C; color: #E6E6E6; border: 1px solid #555555;
    border-radius: 3px; padding: 3px 6px; }
QLineEdit:focus { border: 1px solid #007ACC; }
QToolButton { background: #3C3C3C; color: #E6E6E6; border: 1px solid #555555;
    border-radius: 3px; padding: 4px 9px; }
QToolButton:hover { background: #4A4A4A; }
QPushButton { background: #3C3C3C; color: #E6E6E6; border: 1px solid #555555;
    border-radius: 3px; padding: 4px 12px; }
QPushButton:hover { background: #4A4A4A; }
QCheckBox { color: #E6E6E6; }
QCheckBox::indicator { width: 14px; height: 14px; }
QSplitter::handle { background: #3C3C3C; }
QScrollBar:vertical { background: #1E1E1E; width: 12px; margin: 0; }
QScrollBar::handle:vertical { background: #424242; min-height: 24px; border-radius: 6px; }
QScrollBar::handle:vertical:hover { background: #4F4F4F; }
QScrollBar::add-line, QScrollBar::sub-line { height: 0; width: 0; }
QScrollBar:horizontal { background: #1E1E1E; height: 12px; margin: 0; }
QScrollBar::handle:horizontal { background: #424242; min-width: 24px; border-radius: 6px; }
QWidget#findBar { background: #2D2D30; border-top: 1px solid #3C3C3C; }
QLabel#findStatus { color: #BBBBBB; }
QLabel#previewTitle { font-weight: bold; color: #E6E6E6; background: transparent; }
QLabel#previewHint { color: #9A9A9A; font-size: 9pt; background: transparent; }
QWidget#previewPane { background: #252526; }
QFrame#readOnlyBanner { background: #5A4A1E; border: 1px solid #8A6D00; border-radius: 3px; }
QFrame#readOnlyBanner QLabel { color: #FFE9A8; background: transparent; }
QFrame#readOnlyBanner QPushButton { background: #8A6D00; color: #FFFFFF; }
QStatusBar QLabel#readOnlyIndicator { color: #FFD866; font-weight: bold; }
)");
    }

    return QStringLiteral(R"(
QMainWindow, QDialog { background-color: #F3F3F3; color: #1F2328; }
QMainWindow::separator { background: #D0D7DE; width: 1px; height: 1px; }
QPlainTextEdit, QTextBrowser { background-color: #FFFFFF; color: #1F2328;
    selection-background-color: #B6D7FF; selection-color: #000000; }
QTabWidget::pane { border: 1px solid #D0D7DE; top: -1px; }
QTabBar::tab { background: #ECECEC; color: #444444; padding: 6px 14px;
    border: 1px solid #D0D7DE; border-bottom: none; }
QTabBar::tab:selected { background: #FFFFFF; color: #111111; }
QTabBar::tab:hover { background: #F5F5F5; }
QTabBar::close-button { image: url(:/icons/close-light.png); background: transparent; }
QTabBar::close-button:hover { background: #DDDDDD; border-radius: 2px; }
QMenuBar { background: #F7F7F7; color: #1F2328; }
QMenuBar::item:selected { background: #E5E5E5; }
QMenu { background: #FFFFFF; color: #1F2328; border: 1px solid #D0D7DE; }
QMenu::item:selected { background: #DDEBFF; }
QStatusBar { background: #F0F0F0; color: #1F2328; }
QStatusBar QLabel { color: #1F2328; background: transparent; }
QLineEdit { background: #FFFFFF; color: #1F2328; border: 1px solid #C8C8C8;
    border-radius: 3px; padding: 3px 6px; }
QLineEdit:focus { border: 1px solid #0969DA; }
QToolButton { background: #F5F5F5; color: #1F2328; border: 1px solid #C8C8C8;
    border-radius: 3px; padding: 4px 9px; }
QToolButton:hover { background: #E8E8E8; }
QPushButton { background: #F5F5F5; color: #1F2328; border: 1px solid #C8C8C8;
    border-radius: 3px; padding: 4px 12px; }
QPushButton:hover { background: #E8E8E8; }
QSplitter::handle { background: #D0D7DE; }
QScrollBar:vertical { background: #FFFFFF; width: 12px; margin: 0; }
QScrollBar::handle:vertical { background: #C8C8C8; min-height: 24px; border-radius: 6px; }
QScrollBar::add-line, QScrollBar::sub-line { height: 0; width: 0; }
QScrollBar:horizontal { background: #FFFFFF; height: 12px; margin: 0; }
QScrollBar::handle:horizontal { background: #C8C8C8; min-width: 24px; border-radius: 6px; }
QWidget#findBar { background: #F3F3F3; border-top: 1px solid #D0D7DE; }
QLabel#findStatus { color: #555555; }
QLabel#previewTitle { font-weight: bold; color: #1F2328; background: transparent; }
QLabel#previewHint { color: #6E7781; font-size: 9pt; background: transparent; }
QWidget#previewPane { background: #F3F3F3; }
QFrame#readOnlyBanner { background: #FFF4CE; border: 1px solid #E0C060; border-radius: 3px; }
QFrame#readOnlyBanner QLabel { color: #5A4A1E; background: transparent; }
QFrame#readOnlyBanner QPushButton { background: #F3E2A0; color: #3A2E0C; }
QStatusBar QLabel#readOnlyIndicator { color: #B35C00; font-weight: bold; }
)");
}

} // namespace quillpad

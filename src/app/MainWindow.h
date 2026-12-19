#pragma once

#include "core/EolDetector.h"
#include "core/Encoding.h"
#include "core/SearchEngine.h"
#include "core/SettingsStore.h"
#include "plugin/CommandRegistry.h"
#include "plugin/PluginHost.h"

#include <QFont>
#include <QMainWindow>
#include <QStringList>
#include <QVector>

class QAction;
class QActionGroup;
class QCloseEvent;
class QDragEnterEvent;
class QDropEvent;
class QMenu;
class QTimer;

namespace quillpad {

class ActionRegistry;
class EditorWidget;
class FindBar;
class PluginManager;
class SessionManager;
class StatusBarWidget;
class TabManager;
class ThemeManager;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

    // 命令行路径与启动策略（P1：窗口先显示，插件/会话延后）
    void setStartupPaths(const QStringList &paths);
    void setStartupOptions(bool restoreSession, bool loadPlugins);
    void initializeAfterShow();

    void openPath(const QString &path, int cursorPosition = -1, int scrollValue = -1);
    void openPaths(const QStringList &paths);

protected:
    void closeEvent(QCloseEvent *event) override;
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dropEvent(QDropEvent *event) override;

private slots:
    void newFile();
    void openFileDialog();
    bool saveCurrent();
    void saveCurrentAs();
    void closeCurrentTab();
    void requestCloseTab(int index);
    void onCurrentEditorChanged(EditorWidget *editor);
    void onTabModified(int index, bool modified);
    void onEditorTextChanged();
    void onSearchCriteriaChanged();
    void showFindBar();
    void showReplaceBar();
    void closeFindBar();
    void findNext();
    void findPrevious();
    void replaceOne();
    void replaceAll();
    void goToLine();
    void validateJson();
    void formatJson();
    void toggleTheme();
    void toggleWordWrap(bool on);
    void togglePreview(bool on);
    void adjustFontSize(int delta);
    void resetFontSize();
    void nextTab();
    void previousTab();
    void showAbout();
    void showShortcuts();
    void reloadPlugins();

private:
    void createActions();
    void createMenus();
    void connectSignals();
    void applySettings();
    void connectPluginHost();
    void ensureAtLeastOneTab();

    void updateWindowTitle();
    void updateStatusForCurrent();
    void updateStats();
    void updateFindStatus();
    void updatePreviewAction();
    void updateEolActions();
    void updateRecentMenu();
    void updatePluginsMenu();

    bool saveTab(int index, bool forceSaveAs = false);
    bool maybeSaveTab(int index);
    void closeTabInternal(int index);
    void saveSessionState();
    void restoreSession();

    void applyEncodingConversion(TextEncoding encoding);
    void reinterpretEncoding(TextEncoding encoding);
    void applyEol(EolStyle style);

    void startChunkedLoad(int index);
    void scrollToPosition(int position);

    void scheduleSearch(bool jump);
    void applySearchResult(const SearchResult &result, bool jump);
    void jumpToMatch(int index);
    void clearSearchState();
    void showFindBarInternal(bool replaceFocus);
    void setEditorFontSize(int pointSize);

    ThemeManager *m_theme = nullptr;
    ActionRegistry *m_actions = nullptr;
    TabManager *m_tabs = nullptr;
    FindBar *m_findBar = nullptr;
    StatusBarWidget *m_status = nullptr;
    SessionManager *m_session = nullptr;
    PluginManager *m_plugins = nullptr;

    SettingsStore m_settings;
    CommandRegistry m_commandRegistry;
    PluginHost m_pluginHost;

    QMenu *m_recentMenu = nullptr;
    QMenu *m_pluginsMenu = nullptr;
    QActionGroup *m_eolGroup = nullptr;
    QTimer *m_findDebounce = nullptr;

    QVector<QMetaObject::Connection> m_editorConnections;
    EditorWidget *m_watchedEditor = nullptr;

    QVector<SearchMatch> m_searchMatches;
    int m_currentMatch = -1;
    bool m_searchTruncated = false;
    bool m_searchStale = false;
    quint64 m_searchGeneration = 0;

    QStringList m_startupPaths;
    bool m_restoreSession = true;
    bool m_loadPlugins = true;
    bool m_shuttingDown = false;
    int m_untitledCounter = 0;
    QFont m_editorFont;
};

} // namespace quillpad

#include "MainWindow.h"

#include "Actions.h"
#include "SessionManager.h"
#include "StatusBarWidget.h"
#include "TabManager.h"
#include "ThemeManager.h"

#include "core/DocumentCodec.h"
#include "core/EolDetector.h"
#include "core/LargeFilePolicy.h"

#include "editor/EditorWidget.h"
#include "editor/FindBar.h"
#include "editor/SyntaxTheme.h"

#include "plugin/PluginManager.h"

#include "preview/PreviewPane.h"

#include "util/PathUtils.h"

#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QCloseEvent>
#include <QDebug>
#include <QDir>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QFutureWatcher>
#include <QHash>
#include <QInputDialog>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QLabel>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QMimeData>
#include <QPushButton>
#include <QScrollBar>
#include <QStandardPaths>
#include <QStatusBar>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>
#include <QTimer>
#include <QVBoxLayout>
#include <QtConcurrent>

#include <exception>
#include <memory>

namespace quillpad {

namespace {
constexpr int kAsyncSearchLineThreshold = 20000;

QString openFilter()
{
    return QStringLiteral(
        "文本文件 (*.txt *.md *.markdown *.json *.cpp *.c *.h *.hpp *.log *.ini *.xml);;"
        "所有文件 (*.*)");
}

QString displayTitleForTab(const TabManager::Tab *tab)
{
    if (!tab)
        return QString();
    return tab->filePath.isEmpty() ? tab->displayName : QFileInfo(tab->filePath).fileName();
}
} // namespace

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
{
    setWindowTitle(QStringLiteral("QuillPad"));
    setAcceptDrops(true);
    resize(1280, 840);
    setMinimumSize(820, 520);

    m_theme = new ThemeManager(&m_settings, this);
    m_theme->initialize();

    m_actions = new ActionRegistry(this);
    m_session = new SessionManager(&m_settings);
    m_plugins = new PluginManager(&m_commandRegistry, &m_pluginHost, this);

    auto *central = new QWidget(this);
    auto *layout = new QVBoxLayout(central);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    m_tabs = new TabManager(central);
    m_findBar = new FindBar(central);
    m_findBar->setVisible(false);
    layout->addWidget(m_tabs, 1);
    layout->addWidget(m_findBar);
    setCentralWidget(central);

    m_status = new StatusBarWidget(this);
    statusBar()->addPermanentWidget(m_status);

    m_findDebounce = new QTimer(this);
    m_findDebounce->setSingleShot(true);
    m_findDebounce->setInterval(200);
    connect(m_findDebounce, &QTimer::timeout, this, [this]() { scheduleSearch(false); });

    createActions();
    createMenus();
    connectSignals();
    connectPluginHost();
    applySettings();

    updateStatusForCurrent();
}

MainWindow::~MainWindow()
{
    // m_commandRegistry / m_pluginHost 是值成员，会在 ~QObject 删除子对象之前析构；
    // 若窗口未经 closeEvent 就被销毁（quit()、直接 delete、栈上对象），~PluginManager
    // 里的 unloadAll() 会解引用已销毁的注册表。这里先把插件卸载干净（unloadAll 幂等）。
    if (m_plugins)
        m_plugins->unloadAll();
}

void MainWindow::setStartupPaths(const QStringList &paths)
{
    m_startupPaths = paths;
}

void MainWindow::setStartupOptions(bool restoreSession, bool loadPlugins)
{
    m_restoreSession = restoreSession;
    m_loadPlugins = loadPlugins;
}

void MainWindow::initializeAfterShow()
{
    if (!m_startupPaths.isEmpty()) {
        openPaths(m_startupPaths);
        m_startupPaths.clear();
    } else if (m_restoreSession) {
        restoreSession();
    }
    ensureAtLeastOneTab();

    if (m_loadPlugins) {
        const QString pluginDir = QCoreApplication::applicationDirPath()
                + QStringLiteral("/plugins");
        const int count = m_plugins->loadAll(pluginDir);
        updatePluginsMenu();
        if (count > 0)
            statusBar()->showMessage(QStringLiteral("已加载 %1 个插件").arg(count), 4000);
        else if (!m_plugins->failures().isEmpty())
            statusBar()->showMessage(QStringLiteral("部分插件加载失败，详见日志"), 6000);
    }

    if (EditorWidget *editor = m_tabs->currentEditor())
        editor->setFocus();
    updateStatusForCurrent();
}

void MainWindow::createActions()
{
    m_actions->add(QStringLiteral("file.new"), QStringLiteral("新建(&N)"),
                   QKeySequence::New, QStringLiteral("新建空白文档"));
    m_actions->add(QStringLiteral("file.open"), QStringLiteral("打开(&O)…"),
                   QKeySequence::Open, QStringLiteral("打开文本文件"));
    m_actions->add(QStringLiteral("file.save"), QStringLiteral("保存(&S)"),
                   QKeySequence::Save, QStringLiteral("保存当前文件（未修改时写回原始字节）"));
    m_actions->add(QStringLiteral("file.saveAs"), QStringLiteral("另存为(&A)…"),
                   QKeySequence::SaveAs, QStringLiteral("另存为其他路径"));
    m_actions->add(QStringLiteral("file.close"), QStringLiteral("关闭标签(&C)"),
                   QKeySequence(QStringLiteral("Ctrl+W")), QStringLiteral("关闭当前标签"));
    m_actions->add(QStringLiteral("file.closeAll"), QStringLiteral("全部关闭"),
                   QKeySequence(), QStringLiteral("关闭所有标签"));
    m_actions->add(QStringLiteral("file.quit"), QStringLiteral("退出(&X)"),
                   QKeySequence(QStringLiteral("Ctrl+Q")), QStringLiteral("退出程序"));

    m_actions->add(QStringLiteral("edit.undo"), QStringLiteral("撤销(&U)"), QKeySequence::Undo);
    m_actions->add(QStringLiteral("edit.redo"), QStringLiteral("重做(&R)"), QKeySequence::Redo);
    m_actions->add(QStringLiteral("edit.cut"), QStringLiteral("剪切(&T)"), QKeySequence::Cut);
    m_actions->add(QStringLiteral("edit.copy"), QStringLiteral("复制(&C)"), QKeySequence::Copy);
    m_actions->add(QStringLiteral("edit.paste"), QStringLiteral("粘贴(&P)"), QKeySequence::Paste);
    m_actions->add(QStringLiteral("edit.selectAll"), QStringLiteral("全选(&A)"),
                   QKeySequence::SelectAll);
    m_actions->add(QStringLiteral("edit.find"), QStringLiteral("查找(&F)…"),
                   QKeySequence::Find, QStringLiteral("打开查找条"));
    m_actions->add(QStringLiteral("edit.replace"), QStringLiteral("替换(&H)…"),
                   QKeySequence(QStringLiteral("Ctrl+H")), QStringLiteral("打开替换"));
    m_actions->add(QStringLiteral("edit.findNext"), QStringLiteral("查找下一个"),
                   QKeySequence(QStringLiteral("F3")));
    m_actions->add(QStringLiteral("edit.findPrev"), QStringLiteral("查找上一个"),
                   QKeySequence(QStringLiteral("Shift+F3")));
    m_actions->add(QStringLiteral("edit.goToLine"), QStringLiteral("转到行(&G)…"),
                   QKeySequence(QStringLiteral("Ctrl+G")));
    m_actions->add(QStringLiteral("edit.cursorUp"), QStringLiteral("向上添加光标"),
                   QKeySequence(QStringLiteral("Ctrl+Alt+Up")), QStringLiteral("纵向多光标"));
    m_actions->add(QStringLiteral("edit.cursorDown"), QStringLiteral("向下添加光标"),
                   QKeySequence(QStringLiteral("Ctrl+Alt+Down")), QStringLiteral("纵向多光标"));
    m_actions->add(QStringLiteral("edit.cursorClear"), QStringLiteral("清除额外光标"),
                   QKeySequence(), QStringLiteral("Esc 也可清除额外光标"));

    m_actions->add(QStringLiteral("view.theme"), QStringLiteral("暗色主题(&D)"),
                   QKeySequence(QStringLiteral("Ctrl+Shift+D")), QStringLiteral("亮/暗主题切换"),
                   true);
    m_actions->add(QStringLiteral("view.wrap"), QStringLiteral("自动换行(&W)"),
                   QKeySequence(QStringLiteral("Alt+Z")), QStringLiteral("自动换行"),
                   true);
    QAction *previewAction = m_actions->add(
        QStringLiteral("view.preview"), QStringLiteral("Markdown 预览(&M)"),
        QKeySequence(QStringLiteral("F9")),
        QStringLiteral("显示/隐藏右侧 Markdown 预览（F9 或 Ctrl+Shift+P）"), true);
    // F9 与旧的 Ctrl+Shift+P 都保留；F9 已确认未被其他动作占用。
    previewAction->setShortcuts(QList<QKeySequence>()
                                << QKeySequence(QStringLiteral("F9"))
                                << QKeySequence(QStringLiteral("Ctrl+Shift+P")));
    // Qt 的 ZoomIn 标准键在 Windows 上是 Ctrl++（需要 Shift），而用户手册/帮助里
    // 写的是 Ctrl+=；两者都注册，避免"按文档操作没反应"。
    QAction *zoomInAction = m_actions->add(QStringLiteral("view.zoomIn"), QStringLiteral("放大字号"),
                                           QKeySequence::ZoomIn);
    zoomInAction->setShortcuts(QList<QKeySequence>()
                               << QKeySequence(QKeySequence::ZoomIn)
                               << QKeySequence(QStringLiteral("Ctrl+=")));
    m_actions->add(QStringLiteral("view.zoomOut"), QStringLiteral("缩小字号"),
                   QKeySequence::ZoomOut);
    m_actions->add(QStringLiteral("view.zoomReset"), QStringLiteral("重置字号"),
                   QKeySequence(QStringLiteral("Ctrl+0")));
    m_actions->add(QStringLiteral("view.previewZoomIn"), QStringLiteral("放大预览"),
                   QKeySequence(), QStringLiteral("预览整篇放大 10%（预览内 Ctrl+滚轮）"));
    m_actions->add(QStringLiteral("view.previewZoomOut"), QStringLiteral("缩小预览"),
                   QKeySequence(), QStringLiteral("预览整篇缩小 10%（预览内 Ctrl+滚轮）"));
    m_actions->add(QStringLiteral("view.previewZoomReset"), QStringLiteral("重置预览缩放"),
                   QKeySequence(), QStringLiteral("预览缩放恢复到 100%"));
    m_actions->add(QStringLiteral("view.nextTab"), QStringLiteral("下一个标签"),
                   QKeySequence(QStringLiteral("Ctrl+Tab")));
    m_actions->add(QStringLiteral("view.prevTab"), QStringLiteral("上一个标签"),
                   QKeySequence(QStringLiteral("Ctrl+Shift+Tab")));

    m_actions->add(QStringLiteral("enc.reinterpret.utf8"), QStringLiteral("重新解释为 UTF-8"));
    m_actions->add(QStringLiteral("enc.reinterpret.gb18030"), QStringLiteral("重新解释为 GB18030"));
    m_actions->add(QStringLiteral("enc.reinterpret.latin1"), QStringLiteral("重新解释为 Latin-1"));
    m_actions->add(QStringLiteral("enc.reinterpret.utf16le"), QStringLiteral("重新解释为 UTF-16 LE"));
    m_actions->add(QStringLiteral("enc.reinterpret.utf16be"), QStringLiteral("重新解释为 UTF-16 BE"));
    m_actions->add(QStringLiteral("enc.convert.utf8"), QStringLiteral("转换为 UTF-8"));
    m_actions->add(QStringLiteral("enc.convert.utf8bom"), QStringLiteral("转换为 UTF-8 BOM"));
    m_actions->add(QStringLiteral("enc.convert.gb18030"), QStringLiteral("转换为 GB18030"));

    m_actions->add(QStringLiteral("tools.validateJson"), QStringLiteral("校验 JSON"),
                   QKeySequence(QStringLiteral("Ctrl+Shift+J")));
    m_actions->add(QStringLiteral("tools.formatJson"), QStringLiteral("格式化 JSON"),
                   QKeySequence(QStringLiteral("Ctrl+Alt+J")));
    m_actions->add(QStringLiteral("plugins.reload"), QStringLiteral("重新加载插件"));

    m_actions->add(QStringLiteral("help.shortcuts"), QStringLiteral("快捷键"),
                   QKeySequence(QStringLiteral("F1")));
    m_actions->add(QStringLiteral("help.about"), QStringLiteral("关于"));
}

void MainWindow::createMenus()
{
    QMenu *fileMenu = menuBar()->addMenu(QStringLiteral("文件(&F)"));
    fileMenu->addAction(m_actions->get(QStringLiteral("file.new")));
    fileMenu->addAction(m_actions->get(QStringLiteral("file.open")));
    m_recentMenu = fileMenu->addMenu(QStringLiteral("最近文件(&R)"));
    fileMenu->addSeparator();
    fileMenu->addAction(m_actions->get(QStringLiteral("file.save")));
    fileMenu->addAction(m_actions->get(QStringLiteral("file.saveAs")));
    fileMenu->addSeparator();
    fileMenu->addAction(m_actions->get(QStringLiteral("file.close")));
    fileMenu->addAction(m_actions->get(QStringLiteral("file.closeAll")));
    fileMenu->addSeparator();
    fileMenu->addAction(m_actions->get(QStringLiteral("file.quit")));

    QMenu *editMenu = menuBar()->addMenu(QStringLiteral("编辑(&E)"));
    editMenu->addAction(m_actions->get(QStringLiteral("edit.undo")));
    editMenu->addAction(m_actions->get(QStringLiteral("edit.redo")));
    editMenu->addSeparator();
    editMenu->addAction(m_actions->get(QStringLiteral("edit.cut")));
    editMenu->addAction(m_actions->get(QStringLiteral("edit.copy")));
    editMenu->addAction(m_actions->get(QStringLiteral("edit.paste")));
    editMenu->addAction(m_actions->get(QStringLiteral("edit.selectAll")));
    editMenu->addSeparator();
    editMenu->addAction(m_actions->get(QStringLiteral("edit.find")));
    editMenu->addAction(m_actions->get(QStringLiteral("edit.replace")));
    editMenu->addAction(m_actions->get(QStringLiteral("edit.findNext")));
    editMenu->addAction(m_actions->get(QStringLiteral("edit.findPrev")));
    editMenu->addAction(m_actions->get(QStringLiteral("edit.goToLine")));
    editMenu->addSeparator();
    QMenu *cursorMenu = editMenu->addMenu(QStringLiteral("多光标"));
    cursorMenu->addAction(m_actions->get(QStringLiteral("edit.cursorUp")));
    cursorMenu->addAction(m_actions->get(QStringLiteral("edit.cursorDown")));
    cursorMenu->addAction(m_actions->get(QStringLiteral("edit.cursorClear")));

    QMenu *viewMenu = menuBar()->addMenu(QStringLiteral("查看(&V)"));
    viewMenu->addAction(m_actions->get(QStringLiteral("view.theme")));
    viewMenu->addAction(m_actions->get(QStringLiteral("view.wrap")));
    viewMenu->addAction(m_actions->get(QStringLiteral("view.preview")));
    viewMenu->addSeparator();
    viewMenu->addAction(m_actions->get(QStringLiteral("view.zoomIn")));
    viewMenu->addAction(m_actions->get(QStringLiteral("view.zoomOut")));
    viewMenu->addAction(m_actions->get(QStringLiteral("view.zoomReset")));
    viewMenu->addSeparator();
    viewMenu->addAction(m_actions->get(QStringLiteral("view.previewZoomIn")));
    viewMenu->addAction(m_actions->get(QStringLiteral("view.previewZoomOut")));
    viewMenu->addAction(m_actions->get(QStringLiteral("view.previewZoomReset")));
    viewMenu->addSeparator();
    viewMenu->addAction(m_actions->get(QStringLiteral("view.nextTab")));
    viewMenu->addAction(m_actions->get(QStringLiteral("view.prevTab")));

    QMenu *encodingMenu = menuBar()->addMenu(QStringLiteral("编码(&C)"));
    QMenu *reinterpretMenu = encodingMenu->addMenu(QStringLiteral("重新解释为…"));
    reinterpretMenu->addAction(m_actions->get(QStringLiteral("enc.reinterpret.utf8")));
    reinterpretMenu->addAction(m_actions->get(QStringLiteral("enc.reinterpret.gb18030")));
    reinterpretMenu->addAction(m_actions->get(QStringLiteral("enc.reinterpret.latin1")));
    reinterpretMenu->addAction(m_actions->get(QStringLiteral("enc.reinterpret.utf16le")));
    reinterpretMenu->addAction(m_actions->get(QStringLiteral("enc.reinterpret.utf16be")));
    QMenu *convertMenu = encodingMenu->addMenu(QStringLiteral("转换为…"));
    convertMenu->addAction(m_actions->get(QStringLiteral("enc.convert.utf8")));
    convertMenu->addAction(m_actions->get(QStringLiteral("enc.convert.utf8bom")));
    convertMenu->addAction(m_actions->get(QStringLiteral("enc.convert.gb18030")));

    QMenu *eolMenu = menuBar()->addMenu(QStringLiteral("换行(&W)"));
    m_eolGroup = new QActionGroup(this);
    m_eolGroup->setExclusive(true);
    struct EolEntry { const char *id; const char *text; EolStyle style; };
    const EolEntry entries[] = {
        { "eol.crlf", "CRLF（Windows）", EolStyle::Crlf },
        { "eol.lf", "LF（Unix）", EolStyle::Lf },
        { "eol.cr", "CR（Mac 经典）", EolStyle::Cr },
    };
    for (const EolEntry &entry : entries) {
        QAction *action = m_actions->add(QString::fromLatin1(entry.id),
                                         QString::fromUtf8(entry.text), QKeySequence(),
                                         QString(), true);
        action->setData(static_cast<int>(entry.style));
        m_eolGroup->addAction(action);
        eolMenu->addAction(action);
        connect(action, &QAction::triggered, this, [this, style = entry.style]() {
            applyEol(style);
        });
    }

    QMenu *toolsMenu = menuBar()->addMenu(QStringLiteral("工具(&T)"));
    toolsMenu->addAction(m_actions->get(QStringLiteral("tools.validateJson")));
    toolsMenu->addAction(m_actions->get(QStringLiteral("tools.formatJson")));

    m_pluginsMenu = menuBar()->addMenu(QStringLiteral("插件(&P)"));
    updatePluginsMenu();

    QMenu *helpMenu = menuBar()->addMenu(QStringLiteral("帮助(&H)"));
    helpMenu->addAction(m_actions->get(QStringLiteral("help.shortcuts")));
    helpMenu->addAction(m_actions->get(QStringLiteral("help.about")));
}

void MainWindow::connectSignals()
{
    connect(m_tabs, &QTabWidget::tabCloseRequested, this, &MainWindow::requestCloseTab);
    connect(m_tabs, &TabManager::currentEditorChanged, this, &MainWindow::onCurrentEditorChanged);
    connect(m_tabs, &TabManager::modificationChangedForTab, this, &MainWindow::onTabModified);
    connect(m_tabs, &TabManager::extraCursorsChanged, m_status, &StatusBarWidget::setExtraCursors);
    connect(m_tabs, &TabManager::zoomRequested, this, [this](int delta) {
        adjustFontSize(delta > 0 ? 1 : -1);
    });
    connect(m_tabs, &TabManager::previewVisibilityChanged, this, [this](int, bool) {
        updatePreviewAction();
    });
    connect(m_tabs, &TabManager::previewZoomChanged, this, [this](int percent) {
        m_settings.setPreviewZoom(percent);
        if (isVisible())
            statusBar()->showMessage(QStringLiteral("预览缩放：%1%（Ctrl+滚轮）").arg(percent), 2500);
        updatePreviewAction();
    });

    connect(m_findBar, &FindBar::criteriaChanged, this, &MainWindow::onSearchCriteriaChanged);
    connect(m_findBar, &FindBar::findNext, this, &MainWindow::findNext);
    connect(m_findBar, &FindBar::findPrevious, this, &MainWindow::findPrevious);
    connect(m_findBar, &FindBar::replaceOne, this, &MainWindow::replaceOne);
    connect(m_findBar, &FindBar::replaceAll, this, &MainWindow::replaceAll);
    connect(m_findBar, &FindBar::closeRequested, this, &MainWindow::closeFindBar);

    connect(m_theme, &ThemeManager::themeChanged, this, [this]() {
        m_tabs->refreshTheme();
        QAction *action = m_actions->get(QStringLiteral("view.theme"));
        if (action) {
            const QSignalBlocker blocker(action);
            action->setChecked(m_theme->isDark());
        }
        statusBar()->showMessage(m_theme->isDark() ? QStringLiteral("已切换到暗色主题")
                                                   : QStringLiteral("已切换到亮色主题"),
                                 3000);
    });

    connect(m_actions->get(QStringLiteral("file.new")), &QAction::triggered, this, &MainWindow::newFile);
    connect(m_actions->get(QStringLiteral("file.open")), &QAction::triggered, this, &MainWindow::openFileDialog);
    connect(m_actions->get(QStringLiteral("file.save")), &QAction::triggered, this, &MainWindow::saveCurrent);
    connect(m_actions->get(QStringLiteral("file.saveAs")), &QAction::triggered, this, &MainWindow::saveCurrentAs);
    connect(m_actions->get(QStringLiteral("file.close")), &QAction::triggered, this, &MainWindow::closeCurrentTab);
    connect(m_actions->get(QStringLiteral("file.quit")), &QAction::triggered, this, &QWidget::close);
    connect(m_actions->get(QStringLiteral("file.closeAll")), &QAction::triggered, this, [this]() {
        for (int i = 0; i < m_tabs->count(); ++i) {
            if (!maybeSaveTab(i))
                return;
        }
        while (m_tabs->count() > 0)
            m_tabs->removeTabAndDelete(0);
        ensureAtLeastOneTab();
        updateStatusForCurrent();
    });

    auto bindEditorAction = [this](const char *id, void (QPlainTextEdit::*method)()) {
        connect(m_actions->get(QString::fromLatin1(id)), &QAction::triggered, this,
                [this, method]() {
                    if (EditorWidget *editor = m_tabs->currentEditor())
                        (editor->*method)();
                });
    };
    bindEditorAction("edit.undo", &QPlainTextEdit::undo);
    bindEditorAction("edit.redo", &QPlainTextEdit::redo);
    bindEditorAction("edit.cut", &QPlainTextEdit::cut);
    bindEditorAction("edit.copy", &QPlainTextEdit::copy);
    bindEditorAction("edit.paste", &QPlainTextEdit::paste);
    bindEditorAction("edit.selectAll", &QPlainTextEdit::selectAll);

    connect(m_actions->get(QStringLiteral("edit.find")), &QAction::triggered, this, &MainWindow::showFindBar);
    connect(m_actions->get(QStringLiteral("edit.replace")), &QAction::triggered, this, &MainWindow::showReplaceBar);
    connect(m_actions->get(QStringLiteral("edit.findNext")), &QAction::triggered, this, &MainWindow::findNext);
    connect(m_actions->get(QStringLiteral("edit.findPrev")), &QAction::triggered, this, &MainWindow::findPrevious);
    connect(m_actions->get(QStringLiteral("edit.goToLine")), &QAction::triggered, this, &MainWindow::goToLine);
    connect(m_actions->get(QStringLiteral("edit.cursorUp")), &QAction::triggered, this, [this]() {
        if (EditorWidget *editor = m_tabs->currentEditor())
            editor->addExtraCursorAbove();
    });
    connect(m_actions->get(QStringLiteral("edit.cursorDown")), &QAction::triggered, this, [this]() {
        if (EditorWidget *editor = m_tabs->currentEditor())
            editor->addExtraCursorBelow();
    });
    connect(m_actions->get(QStringLiteral("edit.cursorClear")), &QAction::triggered, this, [this]() {
        if (EditorWidget *editor = m_tabs->currentEditor())
            editor->clearExtraCursors();
    });

    connect(m_actions->get(QStringLiteral("view.theme")), &QAction::toggled, this, [this](bool dark) {
        if (dark != m_theme->isDark())
            m_theme->setTheme(dark ? ThemeManager::Theme::Dark : ThemeManager::Theme::Light);
    });
    connect(m_actions->get(QStringLiteral("view.wrap")), &QAction::toggled, this, &MainWindow::toggleWordWrap);
    connect(m_actions->get(QStringLiteral("view.preview")), &QAction::toggled, this, &MainWindow::togglePreview);
    connect(m_actions->get(QStringLiteral("view.zoomIn")), &QAction::triggered, this, [this]() { adjustFontSize(1); });
    connect(m_actions->get(QStringLiteral("view.zoomOut")), &QAction::triggered, this, [this]() { adjustFontSize(-1); });
    connect(m_actions->get(QStringLiteral("view.zoomReset")), &QAction::triggered, this, &MainWindow::resetFontSize);
    connect(m_actions->get(QStringLiteral("view.previewZoomIn")), &QAction::triggered, this, [this]() {
        m_tabs->setPreviewZoomAll(m_tabs->previewZoomPercent() + PreviewPane::kZoomStepPercent);
    });
    connect(m_actions->get(QStringLiteral("view.previewZoomOut")), &QAction::triggered, this, [this]() {
        m_tabs->setPreviewZoomAll(m_tabs->previewZoomPercent() - PreviewPane::kZoomStepPercent);
    });
    connect(m_actions->get(QStringLiteral("view.previewZoomReset")), &QAction::triggered, this, [this]() {
        m_tabs->setPreviewZoomAll(100);
    });
    connect(m_actions->get(QStringLiteral("view.nextTab")), &QAction::triggered, this, &MainWindow::nextTab);
    connect(m_actions->get(QStringLiteral("view.prevTab")), &QAction::triggered, this, &MainWindow::previousTab);

    auto bindEncoding = [this](const char *id, TextEncoding encoding) {
        connect(m_actions->get(QString::fromLatin1(id)), &QAction::triggered, this,
                [this, encoding]() { reinterpretEncoding(encoding); });
    };
    bindEncoding("enc.reinterpret.utf8", TextEncoding::Utf8);
    bindEncoding("enc.reinterpret.gb18030", TextEncoding::Gb18030);
    bindEncoding("enc.reinterpret.latin1", TextEncoding::Latin1);
    bindEncoding("enc.reinterpret.utf16le", TextEncoding::Utf16LE);
    bindEncoding("enc.reinterpret.utf16be", TextEncoding::Utf16BE);
    connect(m_actions->get(QStringLiteral("enc.convert.utf8")), &QAction::triggered, this,
            [this]() { applyEncodingConversion(TextEncoding::Utf8); });
    connect(m_actions->get(QStringLiteral("enc.convert.utf8bom")), &QAction::triggered, this,
            [this]() { applyEncodingConversion(TextEncoding::Utf8Bom); });
    connect(m_actions->get(QStringLiteral("enc.convert.gb18030")), &QAction::triggered, this,
            [this]() { applyEncodingConversion(TextEncoding::Gb18030); });

    connect(m_actions->get(QStringLiteral("tools.validateJson")), &QAction::triggered, this, &MainWindow::validateJson);
    connect(m_actions->get(QStringLiteral("tools.formatJson")), &QAction::triggered, this, &MainWindow::formatJson);
    connect(m_actions->get(QStringLiteral("plugins.reload")), &QAction::triggered, this, &MainWindow::reloadPlugins);
    connect(m_actions->get(QStringLiteral("help.shortcuts")), &QAction::triggered, this, &MainWindow::showShortcuts);
    connect(m_actions->get(QStringLiteral("help.about")), &QAction::triggered, this, &MainWindow::showAbout);
}

void MainWindow::connectPluginHost()
{
    m_pluginHost.setTextProvider([this]() {
        EditorWidget *editor = m_tabs->currentEditor();
        return editor ? editor->toPlainText() : QString();
    });
    m_pluginHost.setSelectedProvider([this]() {
        EditorWidget *editor = m_tabs->currentEditor();
        return editor ? editor->textCursor().selectedText() : QString();
    });
    m_pluginHost.setReplaceSelection([this](const QString &text) {
        EditorWidget *editor = m_tabs->currentEditor();
        if (!editor || editor->isReadOnly())
            return false;
        QTextCursor cursor = editor->textCursor();
        cursor.insertText(text);
        return true;
    });
    m_pluginHost.setInsertText([this](const QString &text) {
        EditorWidget *editor = m_tabs->currentEditor();
        if (!editor || editor->isReadOnly())
            return false;
        QTextCursor cursor = editor->textCursor();
        cursor.insertText(text);
        return true;
    });
    m_pluginHost.setMessager([this](const QString &message) {
        statusBar()->showMessage(message, 6000);
        qInfo() << "插件消息：" << message;
    });
    m_pluginHost.setConfigGetter([this](const QString &plugin, const QString &key,
                                        const QVariant &defaultValue) {
        return m_settings.pluginValue(plugin, key, defaultValue);
    });
    m_pluginHost.setConfigSetter([this](const QString &plugin, const QString &key,
                                        const QVariant &value) {
        m_settings.setPluginValue(plugin, key, value);
    });
}

void MainWindow::applySettings()
{
    m_editorFont = QFont(m_settings.fontFamily());
    m_editorFont.setPointSize(m_settings.fontSize());
    m_editorFont.setStyleHint(QFont::Monospace);
    m_tabs->applyEditorStyle(m_editorFont);
    m_tabs->setWordWrapForAll(m_settings.wordWrap());
    m_tabs->setPreviewDefaultVisible(m_settings.previewVisible());
    {
        // 恢复持久化的预览缩放；启动阶段静默，不弹"预览缩放"状态栏提示。
        const QSignalBlocker blocker(m_tabs);
        m_tabs->setPreviewZoomAll(m_settings.previewZoom());
    }

    if (QAction *wrapAction = m_actions->get(QStringLiteral("view.wrap"))) {
        const QSignalBlocker blocker(wrapAction);
        wrapAction->setChecked(m_settings.wordWrap());
    }
    if (QAction *themeAction = m_actions->get(QStringLiteral("view.theme"))) {
        const QSignalBlocker blocker(themeAction);
        themeAction->setChecked(m_theme->isDark());
    }

    if (!m_settings.windowGeometry().isEmpty())
        restoreGeometry(m_settings.windowGeometry());
    if (!m_settings.windowState().isEmpty())
        restoreState(m_settings.windowState());
    if (m_settings.windowMaximized())
        setWindowState(windowState() | Qt::WindowMaximized);

    updateRecentMenu();
    updatePreviewAction();
    updateEolActions();
}

void MainWindow::updateRecentMenu()
{
    if (!m_recentMenu)
        return;
    m_recentMenu->clear();
    const QStringList files = m_session->recentFiles();
    if (files.isEmpty()) {
        QAction *empty = m_recentMenu->addAction(QStringLiteral("（无）"));
        empty->setEnabled(false);
        return;
    }
    for (const QString &path : files) {
        QAction *action = m_recentMenu->addAction(util::elidedPath(path, 64));
        action->setToolTip(path);
        action->setStatusTip(path);
        connect(action, &QAction::triggered, this, [this, path]() { openPath(path); });
    }
    m_recentMenu->addSeparator();
    QAction *clear = m_recentMenu->addAction(QStringLiteral("清除最近文件"));
    connect(clear, &QAction::triggered, this, [this]() {
        m_session->clearRecentFiles();
        updateRecentMenu();
    });
}

void MainWindow::updatePluginsMenu()
{
    if (!m_pluginsMenu)
        return;
    m_pluginsMenu->clear();

    const QVector<PluginCommand> commands = m_commandRegistry.commands();
    if (commands.isEmpty()) {
        QAction *empty = m_pluginsMenu->addAction(QStringLiteral("（未加载插件命令）"));
        empty->setEnabled(false);
    } else {
        QStringList pluginOrder;
        QHash<QString, QVector<PluginCommand>> groups;
        for (const PluginCommand &command : commands) {
            if (!pluginOrder.contains(command.pluginName))
                pluginOrder.append(command.pluginName);
            groups[command.pluginName].append(command);
        }
        for (const QString &pluginName : pluginOrder) {
            QMenu *subMenu = m_pluginsMenu->addMenu(pluginName);
            for (const PluginCommand &command : groups.value(pluginName)) {
                QAction *action = subMenu->addAction(command.title);
                if (!command.shortcut.isEmpty())
                    action->setShortcut(command.shortcut);
                if (!command.description.isEmpty())
                    action->setStatusTip(command.description);
                const auto callback = command.callback;
                connect(action, &QAction::triggered, this, [callback]() {
                    try {
                        callback();
                    } catch (const std::exception &ex) {
                        qCritical() << "插件命令抛出异常：" << ex.what();
                    } catch (...) {
                        qCritical() << "插件命令抛出未知异常";
                    }
                });
            }
        }
    }

    m_pluginsMenu->addSeparator();
    if (QAction *reload = m_actions->get(QStringLiteral("plugins.reload")))
        m_pluginsMenu->addAction(reload);
}

void MainWindow::updateWindowTitle()
{
    const TabManager::Tab *tab = m_tabs->currentTab();
    if (!tab) {
        setWindowTitle(QStringLiteral("QuillPad"));
        return;
    }
    QString name = displayTitleForTab(tab);
    if (name.isEmpty())
        name = QStringLiteral("未命名");
    if (tab->editor && tab->editor->document()->isModified())
        name.prepend(QLatin1Char('*'));
    setWindowTitle(QStringLiteral("%1 — QuillPad").arg(name));
}

void MainWindow::updateStatusForCurrent()
{
    const TabManager::Tab *tab = m_tabs->currentTab();
    if (!tab) {
        m_status->setPosition(0, 0);
        m_status->setEncoding(QStringLiteral("—"));
        m_status->setEol(QStringLiteral("—"), false);
        m_status->setReadOnly(false);
        m_status->setSyntax(QStringLiteral("—"));
        m_status->setStats(0, 0);
        m_status->setExtraCursors(0);
        updateWindowTitle();
        updatePreviewAction();
        return;
    }

    DocumentCodec *codec = tab->codec;
    QString encodingText = encodingDisplayName(codec->encoding());
    if (codec->isUnknownEncoding())
        encodingText = QStringLiteral("未知（Latin-1 查看）");
    m_status->setEncoding(encodingText);
    m_status->setEol(EolDetector::shortName(codec->observedEol()), codec->isMixedEol());
    m_status->setReadOnly(tab->editor->isReadOnly(), tab->editor->readOnlyReason());
    m_status->setSyntax(syntaxKindName(syntaxKindForFile(tab->filePath)));

    const QTextCursor cursor = tab->editor->textCursor();
    m_status->setPosition(cursor.blockNumber() + 1, cursor.positionInBlock() + 1);
    m_status->setExtraCursors(tab->editor->extraCursorCount());
    updateStats();
    updateWindowTitle();
    updatePreviewAction();
    updateEolActions();
}

void MainWindow::updateStats()
{
    EditorWidget *editor = m_tabs->currentEditor();
    if (!editor) {
        m_status->setStats(0, 0);
        return;
    }
    const int characters = qMax(0, editor->document()->characterCount() - 1);
    const QTextCursor cursor = editor->textCursor();
    const int selected = cursor.hasSelection() ? qAbs(cursor.anchor() - cursor.position()) : 0;
    m_status->setStats(characters, selected);
}

void MainWindow::updatePreviewAction()
{
    if (!m_actions)
        return;
    QAction *action = m_actions->get(QStringLiteral("view.preview"));
    if (!action)
        return;
    const bool supported = m_tabs->currentSupportsPreview();
    const bool visible = m_tabs->isPreviewVisible(m_tabs->currentIndex());
    {
        const QSignalBlocker blocker(action);
        action->setEnabled(supported);
        action->setChecked(supported && visible);
    }
    // 预览缩放只对"当前标签支持预览且预览可见"时可用。
    const bool zoomEnabled = supported && visible;
    static const char *const kZoomActionIds[] = {
        "view.previewZoomIn",
        "view.previewZoomOut",
        "view.previewZoomReset",
    };
    for (const char *id : kZoomActionIds) {
        if (QAction *zoomAction = m_actions->get(QString::fromLatin1(id))) {
            const QSignalBlocker blocker(zoomAction);
            zoomAction->setEnabled(zoomEnabled);
        }
    }
}

void MainWindow::updateEolActions()
{
    if (!m_eolGroup)
        return;
    const TabManager::Tab *tab = m_tabs->currentTab();
    const int dominant = tab ? static_cast<int>(tab->codec->dominantEol()) : -1;
    for (QAction *action : m_eolGroup->actions()) {
        const QSignalBlocker blocker(action);
        action->setChecked(action->data().toInt() == dominant);
    }
}

void MainWindow::onCurrentEditorChanged(EditorWidget *editor)
{
    for (const QMetaObject::Connection &connection : m_editorConnections)
        disconnect(connection);
    m_editorConnections.clear();
    m_watchedEditor = editor;

    if (editor) {
        m_editorConnections.append(connect(editor, &EditorWidget::cursorInfoChanged, this,
                                           [this](int line, int column) {
                                               m_status->setPosition(line, column);
                                               updateStats();
                                           }));
        m_editorConnections.append(connect(editor, &QPlainTextEdit::selectionChanged, this,
                                           [this]() { updateStats(); }));
        m_editorConnections.append(connect(editor, &QPlainTextEdit::textChanged, this,
                                           &MainWindow::onEditorTextChanged));
        m_editorConnections.append(connect(editor, &EditorWidget::readOnlyReasonChanged, this,
                                           [this](const QString &) { updateStatusForCurrent(); }));
        m_editorConnections.append(connect(editor, &EditorWidget::searchIndexChanged, this,
                                           [this](int) { updateFindStatus(); }));
    }

    clearSearchState();
    if (m_findBar->isVisible() && !m_findBar->searchText().isEmpty())
        m_findDebounce->start();
    updateStatusForCurrent();
}

void MainWindow::onTabModified(int index, bool modified)
{
    Q_UNUSED(index);
    Q_UNUSED(modified);
    updateWindowTitle();
}

void MainWindow::onEditorTextChanged()
{
    updateStats();
    if (m_findBar->isVisible() && !m_findBar->searchText().isEmpty()) {
        m_searchStale = true;
        m_findDebounce->start();
    }
}

void MainWindow::newFile()
{
    TextEncoding encoding = TextEncoding::Utf8;
    EolStyle eol = EolStyle::Crlf;
    if (const TabManager::Tab *current = m_tabs->currentTab()) {
        encoding = current->codec->encoding();
        eol = current->codec->dominantEol();
    }
    ++m_untitledCounter;
    const QString name = QStringLiteral("未命名 %1").arg(m_untitledCounter);
    const int index = m_tabs->addEmptyDocument(name, encoding, eol);
    m_tabs->setCurrentIndex(index);
    if (EditorWidget *editor = m_tabs->editorAt(index)) {
        editor->setFocus();
        editor->document()->setModified(false);
    }
    updateStatusForCurrent();
}

void MainWindow::openFileDialog()
{
    QString startDir = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    if (const TabManager::Tab *tab = m_tabs->currentTab()) {
        if (!tab->filePath.isEmpty())
            startDir = QFileInfo(tab->filePath).absolutePath();
    }
    const QStringList paths = QFileDialog::getOpenFileNames(
        this, QStringLiteral("打开文件"), startDir, openFilter());
    if (!paths.isEmpty())
        openPaths(paths);
}

void MainWindow::openPaths(const QStringList &paths)
{
    for (const QString &path : paths) {
        if (!path.trimmed().isEmpty())
            openPath(path.trimmed());
    }
}

void MainWindow::openPath(const QString &path, int cursorPosition, int scrollValue)
{
    const QFileInfo info(path);
    if (!info.exists() || !info.isFile()) {
        QMessageBox::warning(this, QStringLiteral("打开失败"),
                             QStringLiteral("文件不存在或不是普通文件：\n%1").arg(path));
        return;
    }
    const QString absolute = info.absoluteFilePath();
    const int existing = m_tabs->indexOfPath(absolute);
    if (existing >= 0) {
        m_tabs->setCurrentIndex(existing);
        m_tabs->currentEditor()->setFocus();
        return;
    }

    auto codec = std::make_unique<DocumentCodec>();
    QString error;
    if (!codec->loadFromFile(absolute, &error)) {
        QMessageBox::warning(this, QStringLiteral("打开失败"), error);
        return;
    }

    const bool large = codec->isLargeFile();
    const bool binary = codec->isBinary();
    const bool unknown = codec->isUnknownEncoding();

    const int index = m_tabs->addDocument(std::move(codec), absolute);
    m_tabs->setCurrentIndex(index);
    m_session->addRecentFile(absolute);
    updateRecentMenu();

    if (large) {
        startChunkedLoad(index);
    } else if (cursorPosition >= 0 || scrollValue >= 0) {
        EditorWidget *editor = m_tabs->editorAt(index);
        if (editor) {
            if (cursorPosition >= 0)
                scrollToPosition(cursorPosition);
            if (scrollValue >= 0)
                editor->verticalScrollBar()->setValue(scrollValue);
        }
    }

    updateStatusForCurrent();
    if (binary) {
        statusBar()->showMessage(QStringLiteral("疑似二进制文件，已只读打开。"), 6000);
    } else if (unknown) {
        statusBar()->showMessage(
            QStringLiteral("无法确定编码，已只读打开；可用「编码 → 重新解释」修正。"), 8000);
    } else if (large) {
        statusBar()->showMessage(QStringLiteral("文件较大，正在分块加载…"), 4000);
    } else {
        QString openedMessage = QStringLiteral("已打开：%1").arg(absolute);
        if (m_tabs->supportsPreview(index) && !m_tabs->isPreviewVisible(index))
            openedMessage += QStringLiteral("（F9 显示预览）");
        statusBar()->showMessage(openedMessage, 3000);
    }
}

void MainWindow::scrollToPosition(int position)
{
    EditorWidget *editor = m_tabs->currentEditor();
    if (!editor)
        return;
    QTextCursor cursor(editor->document());
    cursor.setPosition(qBound(0, position, qMax(0, editor->document()->characterCount() - 1)));
    editor->setTextCursor(cursor);
    editor->centerCursor();
}

void MainWindow::startChunkedLoad(int index)
{
    TabManager::Tab *tab = m_tabs->tabAt(index);
    if (!tab)
        return;

    struct State {
        QString text;
        int offset = 0;
        EditorWidget *editor = nullptr;
    };
    auto state = std::make_shared<State>();
    state->text = tab->codec->text();
    state->editor = tab->editor;
    if (tab->forceButton)
        tab->forceButton->setEnabled(false);   // 加载完成前不允许强制编辑

    auto *timer = new QTimer(this);
    timer->setInterval(0);
    connect(timer, &QTimer::timeout, this, [this, timer, state]() {
        const int indexNow = m_tabs->indexOfEditor(state->editor);
        if (indexNow < 0) {
            timer->stop();
            timer->deleteLater();
            return;
        }
        if (state->offset >= state->text.size()) {
            state->editor->endBulkAppend();
            TabManager::Tab *current = m_tabs->tabAt(indexNow);
            if (current) {
                current->codec->setDirty(false);
                state->editor->setReadOnlyWithReason(current->codec->readOnlyReason());
                if (current->forceButton)
                    current->forceButton->setEnabled(true);
                statusBar()->showMessage(
                    QStringLiteral("大文件加载完成：%1（分块加载，只读）")
                        .arg(LargeFilePolicy::humanSize(current->codec->originalSize())),
                    6000);
            }
            updateStatusForCurrent();
            timer->stop();
            timer->deleteLater();
            return;
        }
        const int chunk = qMin(LargeFilePolicy::kChunkBytes, state->text.size() - state->offset);
        state->editor->appendTextChunk(state->text.mid(state->offset, chunk));
        state->offset += chunk;
        const int percent = state->text.isEmpty()
                ? 100
                : static_cast<int>(100.0 * state->offset / state->text.size());
        statusBar()->showMessage(QStringLiteral("正在加载大文件… %1%").arg(percent));
    });
    timer->start();
}

bool MainWindow::saveCurrent()
{
    return saveTab(m_tabs->currentIndex());
}

void MainWindow::saveCurrentAs()
{
    if (m_tabs->currentEditor())
        saveTab(m_tabs->currentIndex(), true);
}

bool MainWindow::saveTab(int index, bool forceSaveAs)
{
    TabManager::Tab *tab = m_tabs->tabAt(index);
    if (!tab || !tab->editor)
        return false;

    EditorWidget *editor = tab->editor;
    DocumentCodec *codec = tab->codec;
    const bool modified = editor->document()->isModified() || codec->isDirty();

    QString path = tab->filePath;
    if (forceSaveAs || path.isEmpty() || editor->isReadOnly()) {
        const QString startDir = path.isEmpty() ? QStandardPaths::writableLocation(
                                                      QStandardPaths::DocumentsLocation)
                                                : QFileInfo(path).absolutePath();
        const QString suggested = path.isEmpty()
                ? (tab->displayName.isEmpty() ? QStringLiteral("未命名.txt") : tab->displayName)
                : QFileInfo(path).fileName();
        path = QFileDialog::getSaveFileName(this, QStringLiteral("保存文件"),
                                            QDir(startDir).filePath(suggested), openFilter());
        if (path.isEmpty())
            return false;
    }

    if (modified && codec->isMixedEol() && !tab->mixedEolConfirmed) {
        QMessageBox box(QMessageBox::Question, QStringLiteral("混合换行"),
                        QStringLiteral("文件包含混合换行，保存时将统一为 %1。是否继续？")
                            .arg(EolDetector::displayName(codec->dominantEol())),
                        QMessageBox::Save | QMessageBox::Cancel, this);
        box.setButtonText(QMessageBox::Save, QStringLiteral("保存并统一"));
        box.setButtonText(QMessageBox::Cancel, QStringLiteral("取消"));
        if (box.exec() != QMessageBox::Save)
            return false;
        tab->mixedEolConfirmed = true;
    }

    const QString currentText = editor->toPlainText();
    if (modified) {
        codec->setTextQuiet(currentText);
        codec->setDirty(true);
        if (!codec->canEncodeCurrentText()) {
            QMessageBox box(QMessageBox::Warning, QStringLiteral("编码冲突"),
                            QStringLiteral("当前编码（%1）无法无损表示文档中的部分字符。")
                                .arg(encodingDisplayName(codec->encoding())),
                            QMessageBox::NoButton, this);
            box.setInformativeText(QStringLiteral("可转换为 UTF-8 后保存，或取消后自行处理。"));
            QPushButton *convertButton = box.addButton(QStringLiteral("转 UTF-8 保存"),
                                                       QMessageBox::AcceptRole);
            box.addButton(QStringLiteral("取消"), QMessageBox::RejectRole);
            box.exec();
            if (box.clickedButton() != convertButton)
                return false;

            QString convertError;
            if (!codec->convertToUtf8ForSave(&convertError)) {
                QMessageBox::warning(this, QStringLiteral("转换失败"), convertError);
                return false;
            }
        }
    }

    QString error;
    if (!codec->saveToFile(path, currentText, &error)) {
        QMessageBox::warning(this, QStringLiteral("保存失败"),
                             QStringLiteral("%1\n\n可使用「另存为」保存到其他位置。").arg(error));
        return false;
    }

    editor->document()->setModified(false);
    codec->setDirty(false);
    codec->markEolUnified();
    tab->filePath = path;
    tab->displayName = QFileInfo(path).fileName();
    tab->filePermissionReadOnly = false;
    tab->mixedEolConfirmed = false;
    if (tab->preview)
        tab->preview->setBaseDirectory(QFileInfo(path).absolutePath());
    if (editor->isReadOnly() && codec->readOnlyReason().isEmpty())
        editor->setReadOnlyWithReason(QString());

    m_tabs->updateTabTitle(index);
    m_session->addRecentFile(path);
    updateRecentMenu();
    updateStatusForCurrent();
    statusBar()->showMessage(QStringLiteral("已保存：%1").arg(path), 4000);
    return true;
}

bool MainWindow::maybeSaveTab(int index)
{
    TabManager::Tab *tab = m_tabs->tabAt(index);
    if (!tab || !tab->editor)
        return true;
    if (!tab->editor->document()->isModified() && !tab->codec->isDirty())
        return true;

    const QString title = displayTitleForTab(tab);
    QMessageBox box(QMessageBox::Warning, QStringLiteral("未保存的修改"),
                    QStringLiteral("「%1」有未保存的修改，是否保存？")
                        .arg(title.isEmpty() ? QStringLiteral("未命名") : title),
                    QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel, this);
    box.setButtonText(QMessageBox::Save, QStringLiteral("保存"));
    box.setButtonText(QMessageBox::Discard, QStringLiteral("不保存"));
    box.setButtonText(QMessageBox::Cancel, QStringLiteral("取消"));
    box.setDefaultButton(QMessageBox::Save);
    const int result = box.exec();
    if (result == QMessageBox::Save)
        return saveTab(index);
    if (result == QMessageBox::Discard)
        return true;
    return false;
}

void MainWindow::closeCurrentTab()
{
    requestCloseTab(m_tabs->currentIndex());
}

void MainWindow::requestCloseTab(int index)
{
    if (index < 0 || index >= m_tabs->count())
        return;
    if (!maybeSaveTab(index))
        return;
    closeTabInternal(index);
}

void MainWindow::closeTabInternal(int index)
{
    m_tabs->removeTabAndDelete(index);
    clearSearchState();
    if (m_tabs->count() == 0 && !m_shuttingDown)
        newFile();
    updateStatusForCurrent();
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    m_shuttingDown = true;
    for (int i = 0; i < m_tabs->count(); ++i) {
        if (!maybeSaveTab(i)) {
            m_shuttingDown = false;
            event->ignore();
            return;
        }
    }

    saveSessionState();
    m_plugins->unloadAll();
    m_settings.sync();
    event->accept();
}

void MainWindow::saveSessionState()
{
    QVector<SessionManager::Entry> entries;
    for (int i = 0; i < m_tabs->count(); ++i) {
        const TabManager::Tab *tab = m_tabs->tabAt(i);
        if (!tab || tab->filePath.isEmpty())
            continue;
        SessionManager::Entry entry;
        entry.path = tab->filePath;
        entry.cursorPosition = tab->editor->textCursor().position();
        entry.scrollValue = tab->editor->verticalScrollBar()->value();
        entries.append(entry);
    }
    m_session->saveSession(entries);
    m_settings.setWindowGeometry(saveGeometry());
    m_settings.setWindowState(saveState());
    m_settings.setWindowMaximized(isMaximized());
}

void MainWindow::restoreSession()
{
    const QVector<SessionManager::Entry> entries = m_session->loadSession();
    if (entries.isEmpty())
        return;
    int opened = 0;
    for (const SessionManager::Entry &entry : entries) {
        if (!QFileInfo::exists(entry.path))
            continue;
        openPath(entry.path, entry.cursorPosition, entry.scrollValue);
        ++opened;
    }
    if (opened > 0)
        statusBar()->showMessage(QStringLiteral("已恢复 %1 个文件").arg(opened), 4000);
}

void MainWindow::ensureAtLeastOneTab()
{
    if (m_tabs->count() == 0)
        newFile();
}

void MainWindow::applyEol(EolStyle style)
{
    TabManager::Tab *tab = m_tabs->currentTab();
    if (!tab)
        return;
    tab->codec->setDominantEol(style);
    tab->editor->document()->setModified(true);
    tab->mixedEolConfirmed = false;
    updateStatusForCurrent();
    statusBar()->showMessage(
        QStringLiteral("换行已设置为 %1，保存时生效").arg(EolDetector::displayName(style)), 4000);
}

void MainWindow::applyEncodingConversion(TextEncoding encoding)
{
    TabManager::Tab *tab = m_tabs->currentTab();
    if (!tab)
        return;
    tab->codec->setEncoding(encoding);
    tab->editor->document()->setModified(true);
    updateStatusForCurrent();
    statusBar()->showMessage(
        QStringLiteral("已转换为 %1，保存后生效").arg(encodingDisplayName(encoding)), 4000);
}

void MainWindow::reinterpretEncoding(TextEncoding encoding)
{
    TabManager::Tab *tab = m_tabs->currentTab();
    if (!tab)
        return;
    QString error;
    if (!tab->codec->reinterpretAs(encoding, &error)) {
        QMessageBox::warning(this, QStringLiteral("重新解释失败"),
                             QStringLiteral("按 %1 无法解码该文件：\n%2")
                                 .arg(encodingDisplayName(encoding), error));
        return;
    }

    EditorWidget *editor = tab->editor;
    editor->setPlainText(tab->codec->text());
    editor->document()->setModified(false);
    editor->document()->clearUndoRedoStacks();
    if (!tab->filePath.isEmpty())
        editor->applySyntaxForFile(tab->filePath);
    editor->setReadOnlyWithReason(tab->codec->readOnlyReason());
    if (tab->preview->isVisible())
        tab->preview->updateNow(tab->codec->text());

    updateStatusForCurrent();
    statusBar()->showMessage(
        QStringLiteral("已按 %1 重新解释；未编辑时保存仍写回原始字节")
            .arg(encodingDisplayName(encoding)),
        6000);
}

void MainWindow::showFindBar()
{
    showFindBarInternal(false);
}

void MainWindow::showReplaceBar()
{
    showFindBarInternal(true);
}

void MainWindow::showFindBarInternal(bool replaceFocus)
{
    EditorWidget *editor = m_tabs->currentEditor();
    if (editor) {
        const QString selection = editor->textCursor().selectedText();
        if (!selection.isEmpty() && selection.size() < 200
            && !selection.contains(QChar::ParagraphSeparator)) {
            m_findBar->setSearchText(selection);
        }
    }
    m_findBar->setVisible(true);
    if (replaceFocus)
        m_findBar->focusReplace();
    else
        m_findBar->focusSearch();

    if (!m_findBar->searchText().isEmpty())
        m_findDebounce->start();
    else
        m_findBar->setStatusText(QStringLiteral("输入后自动查找"));
}

void MainWindow::closeFindBar()
{
    m_findBar->setVisible(false);
    clearSearchState();
    if (EditorWidget *editor = m_tabs->currentEditor())
        editor->setFocus();
}

void MainWindow::onSearchCriteriaChanged()
{
    if (m_findBar->searchText().isEmpty()) {
        clearSearchState();
        m_findBar->setStatusText(QStringLiteral("输入后自动查找"));
        return;
    }
    m_findDebounce->start();
}

void MainWindow::scheduleSearch(bool jump)
{
    EditorWidget *editor = m_tabs->currentEditor();
    if (!editor)
        return;

    const SearchOptions options = m_findBar->options();
    if (options.query.isEmpty()) {
        clearSearchState();
        m_findBar->setStatusText(QStringLiteral("输入后自动查找"));
        return;
    }

    ++m_searchGeneration;
    const quint64 generation = m_searchGeneration;
    const QString text = editor->toPlainText();
    const int lines = editor->blockCount();

    if (lines > kAsyncSearchLineThreshold) {
        m_findBar->setStatusText(QStringLiteral("正在查找…"));
        auto *watcher = new QFutureWatcher<SearchResult>(this);
        connect(watcher, &QFutureWatcher<SearchResult>::finished, this,
                [this, watcher, generation, jump]() {
                    const SearchResult result = watcher->result();
                    watcher->deleteLater();
                    if (generation != m_searchGeneration)
                        return;
                    applySearchResult(result, jump);
                });
        watcher->setFuture(QtConcurrent::run([text, options]() {
            return SearchEngine::findAll(text, options);
        }));
    } else {
        applySearchResult(SearchEngine::findAll(text, options), jump);
    }
}

void MainWindow::applySearchResult(const SearchResult &result, bool jump)
{
    EditorWidget *editor = m_tabs->currentEditor();
    if (!editor)
        return;

    m_searchStale = false;
    m_searchTruncated = result.truncated;

    if (!result.error.isEmpty()) {
        m_searchMatches.clear();
        m_currentMatch = -1;
        editor->clearSearchHighlights();
        m_findBar->setStatusText(result.error);
        return;
    }

    m_searchMatches = result.matches;
    if (m_searchMatches.isEmpty()) {
        m_currentMatch = -1;
        editor->clearSearchHighlights();
        m_findBar->setStatusText(QStringLiteral("未找到"));
        return;
    }

    const int index = SearchEngine::nextMatchIndex(m_searchMatches, editor->textCursor().position(),
                                                   true, true);
    if (jump) {
        jumpToMatch(index);
    } else {
        m_currentMatch = index;
        editor->setSearchHighlights(m_searchMatches, index);
        updateFindStatus();
    }
}

void MainWindow::jumpToMatch(int index)
{
    EditorWidget *editor = m_tabs->currentEditor();
    if (!editor || index < 0 || index >= m_searchMatches.size())
        return;

    const SearchMatch match = m_searchMatches.at(index);
    QTextCursor cursor(editor->document());
    cursor.setPosition(match.position);
    cursor.setPosition(match.position + match.length, QTextCursor::KeepAnchor);
    editor->setTextCursor(cursor);
    editor->centerCursor();
    m_currentMatch = index;
    editor->setCurrentSearchIndex(index);
    updateFindStatus();
}

void MainWindow::updateFindStatus()
{
    if (m_searchMatches.isEmpty()) {
        m_findBar->setStatusText(QStringLiteral("未找到"));
        return;
    }
    const QString total = m_searchTruncated
            ? QStringLiteral("至少 %1").arg(m_searchMatches.size())
            : QString::number(m_searchMatches.size());
    QString text;
    if (m_currentMatch >= 0)
        text = QStringLiteral("第 %1 / 共 %2 处").arg(m_currentMatch + 1).arg(total);
    else
        text = QStringLiteral("共 %1 处").arg(total);
    if (m_searchMatches.size() > 5000)
        text += QStringLiteral("（已高亮前 5000）");
    m_findBar->setStatusText(text);
}

void MainWindow::findNext()
{
    if (m_searchMatches.isEmpty() || m_searchStale) {
        scheduleSearch(true);
        return;
    }
    EditorWidget *editor = m_tabs->currentEditor();
    if (!editor)
        return;
    const int index = SearchEngine::nextMatchIndex(m_searchMatches, editor->textCursor().position(),
                                                   true, true);
    jumpToMatch(index);
}

void MainWindow::findPrevious()
{
    if (m_searchMatches.isEmpty() || m_searchStale) {
        scheduleSearch(true);
        return;
    }
    EditorWidget *editor = m_tabs->currentEditor();
    if (!editor)
        return;
    const int index = SearchEngine::nextMatchIndex(m_searchMatches, editor->textCursor().position(),
                                                   false, true);
    jumpToMatch(index);
}

void MainWindow::replaceOne()
{
    EditorWidget *editor = m_tabs->currentEditor();
    if (!editor || editor->isReadOnly())
        return;

    if (m_searchMatches.isEmpty() || m_searchStale) {
        scheduleSearch(true);
        return;
    }
    if (m_currentMatch < 0 || m_currentMatch >= m_searchMatches.size()) {
        findNext();
        return;
    }

    const SearchMatch match = m_searchMatches.at(m_currentMatch);
    QTextCursor cursor(editor->document());
    cursor.setPosition(match.position);
    cursor.setPosition(match.position + match.length, QTextCursor::KeepAnchor);
    cursor.insertText(m_findBar->replacement());
    m_searchStale = true;
    scheduleSearch(true);
}

void MainWindow::replaceAll()
{
    EditorWidget *editor = m_tabs->currentEditor();
    if (!editor || editor->isReadOnly())
        return;
    if (m_searchMatches.isEmpty()) {
        scheduleSearch(false);
        return;
    }
    if (m_searchStale) {
        scheduleSearch(false);
        statusBar()->showMessage(QStringLiteral("文档已修改，正在重新查找，请稍后再替换。"), 4000);
        return;
    }

    const QString replacement = m_findBar->replacement();
    const int count = m_searchMatches.size();
    QTextCursor group(editor->document());
    group.beginEditBlock();
    for (int i = m_searchMatches.size() - 1; i >= 0; --i) {
        const SearchMatch &match = m_searchMatches.at(i);
        QTextCursor cursor(editor->document());
        cursor.setPosition(match.position);
        cursor.setPosition(match.position + match.length, QTextCursor::KeepAnchor);
        cursor.insertText(replacement);
    }
    group.endEditBlock();

    statusBar()->showMessage(QStringLiteral("已替换 %1 处").arg(count), 5000);
    scheduleSearch(false);
}

void MainWindow::clearSearchState()
{
    ++m_searchGeneration;
    m_searchMatches.clear();
    m_currentMatch = -1;
    m_searchTruncated = false;
    m_searchStale = false;
    if (EditorWidget *editor = m_tabs->currentEditor())
        editor->clearSearchHighlights();
}

void MainWindow::goToLine()
{
    EditorWidget *editor = m_tabs->currentEditor();
    if (!editor)
        return;
    bool ok = false;
    const int line = QInputDialog::getInt(this, QStringLiteral("转到行"),
                                          QStringLiteral("行号（1 - %1）：").arg(editor->blockCount()),
                                          1, 1, editor->blockCount(), 1, &ok);
    if (!ok)
        return;
    const QTextBlock block = editor->document()->findBlockByNumber(line - 1);
    if (!block.isValid())
        return;
    QTextCursor cursor(block);
    editor->setTextCursor(cursor);
    editor->centerCursor();
}

void MainWindow::validateJson()
{
    EditorWidget *editor = m_tabs->currentEditor();
    if (!editor)
        return;
    const QString text = editor->toPlainText();
    QJsonParseError error;
    QJsonDocument::fromJson(text.toUtf8(), &error);
    if (error.error == QJsonParseError::NoError) {
        QMessageBox::information(this, QStringLiteral("JSON 校验"),
                                 QStringLiteral("JSON 语法有效。"));
        return;
    }

    const QByteArray utf8 = text.toUtf8();
    const QString prefix = QString::fromUtf8(utf8.left(qBound(0, error.offset, utf8.size())));
    QTextCursor cursor(editor->document());
    cursor.setPosition(prefix.size());
    editor->setTextCursor(cursor);
    editor->centerCursor();
    QMessageBox::warning(this, QStringLiteral("JSON 校验失败"),
                         QStringLiteral("%1\n行 %2，列 %3")
                             .arg(error.errorString())
                             .arg(cursor.blockNumber() + 1)
                             .arg(cursor.positionInBlock() + 1));
}

void MainWindow::formatJson()
{
    EditorWidget *editor = m_tabs->currentEditor();
    if (!editor)
        return;
    if (editor->isReadOnly()) {
        statusBar()->showMessage(QStringLiteral("当前文档为只读，无法格式化。"), 4000);
        return;
    }
    const QString text = editor->toPlainText();
    QJsonParseError error;
    const QJsonDocument document = QJsonDocument::fromJson(text.toUtf8(), &error);
    if (error.error != QJsonParseError::NoError) {
        QMessageBox::warning(this, QStringLiteral("格式化失败"),
                             QStringLiteral("%1\n位置 %2")
                                 .arg(error.errorString())
                                 .arg(error.offset));
        return;
    }
    const QString formatted = QString::fromUtf8(document.toJson(QJsonDocument::Indented));
    QTextCursor cursor(editor->document());
    cursor.beginEditBlock();
    cursor.select(QTextCursor::Document);
    cursor.insertText(formatted);
    cursor.endEditBlock();
    editor->document()->setModified(true);
    statusBar()->showMessage(QStringLiteral("已格式化 JSON（可撤销，未自动保存）"), 5000);
}

void MainWindow::toggleTheme()
{
    m_theme->toggleTheme();
}

void MainWindow::toggleWordWrap(bool on)
{
    m_tabs->setWordWrapForAll(on);
    m_settings.setWordWrap(on);
    statusBar()->showMessage(on ? QStringLiteral("已开启自动换行")
                                : QStringLiteral("已关闭自动换行"),
                             3000);
}

void MainWindow::togglePreview(bool on)
{
    const int index = m_tabs->currentIndex();
    if (!m_tabs->currentSupportsPreview()) {
        updatePreviewAction();
        return;
    }
    m_tabs->setPreviewVisible(index, on);
    // 记忆本次选择：新标签沿用，并持久化到设置（重启后恢复）。
    m_tabs->setPreviewDefaultVisible(on);
    m_settings.setPreviewVisible(on);
    updatePreviewAction();
}

void MainWindow::adjustFontSize(int delta)
{
    setEditorFontSize(m_editorFont.pointSize() + delta);
}

void MainWindow::resetFontSize()
{
    setEditorFontSize(11);
}

void MainWindow::setEditorFontSize(int pointSize)
{
    const int size = qBound(6, pointSize, 72);
    if (size == m_editorFont.pointSize())
        return;
    m_editorFont.setPointSize(size);
    m_tabs->applyEditorStyle(m_editorFont);
    m_settings.setFont(m_editorFont.family(), size);
    statusBar()->showMessage(QStringLiteral("字号：%1 pt").arg(size), 2500);
}

void MainWindow::nextTab()
{
    if (m_tabs->count() < 2)
        return;
    m_tabs->setCurrentIndex((m_tabs->currentIndex() + 1) % m_tabs->count());
}

void MainWindow::previousTab()
{
    if (m_tabs->count() < 2)
        return;
    const int count = m_tabs->count();
    m_tabs->setCurrentIndex((m_tabs->currentIndex() - 1 + count) % count);
}

void MainWindow::reloadPlugins()
{
    const QString pluginDir = QCoreApplication::applicationDirPath() + QStringLiteral("/plugins");
    const int count = m_plugins->loadAll(pluginDir);
    updatePluginsMenu();
    statusBar()->showMessage(QStringLiteral("插件重新加载：%1 个成功，%2 个失败")
                                 .arg(count)
                                 .arg(m_plugins->failures().size()),
                             5000);
}

void MainWindow::showAbout()
{
    QMessageBox::about(
        this, QStringLiteral("关于 QuillPad"),
        QStringLiteral(
            "<h3>QuillPad 1.0</h3>"
            "<p>离线、Windows 本地、多标签文本/笔记编辑器。</p>"
            "<p>基于 Qt %1 + C++17；Markdown 渲染使用 md4c（MIT）。</p>"
            "<p><b>本项目不含任何 AI 功能，也不联网。</b>项目名为沿用的产品名。</p>"
            "<p>设计重心：不弄坏文件、不崩、不卡。</p>")
            .arg(QString::fromLatin1(qVersion())));
}

void MainWindow::showShortcuts()
{
    QMessageBox::information(
        this, QStringLiteral("快捷键"),
        QStringLiteral(
            "<table cellspacing='6'>"
            "<tr><td><b>Ctrl+N / Ctrl+O</b></td><td>新建 / 打开</td></tr>"
            "<tr><td><b>Ctrl+S / Ctrl+Shift+S</b></td><td>保存 / 另存为</td></tr>"
            "<tr><td><b>Ctrl+W / Ctrl+Q</b></td><td>关闭标签 / 退出</td></tr>"
            "<tr><td><b>Ctrl+F / Ctrl+H</b></td><td>查找 / 替换</td></tr>"
            "<tr><td><b>F3 / Shift+F3</b></td><td>查找下一个 / 上一个</td></tr>"
            "<tr><td><b>Ctrl+G</b></td><td>转到行</td></tr>"
            "<tr><td><b>Alt+点击</b></td><td>添加额外光标</td></tr>"
            "<tr><td><b>Ctrl+Alt+↑/↓</b></td><td>纵向添加光标（列编辑）</td></tr>"
            "<tr><td><b>Esc</b></td><td>清除额外光标 / 关闭查找条</td></tr>"
            "<tr><td><b>F9 / Ctrl+Shift+P</b></td><td>显示/隐藏 Markdown 预览</td></tr>"
            "<tr><td><b>Ctrl+滚轮（预览内）</b></td><td>预览整篇缩放 50%–300%</td></tr>"
            "<tr><td><b>Ctrl+Shift+D</b></td><td>亮/暗主题</td></tr>"
            "<tr><td><b>Alt+Z</b></td><td>自动换行</td></tr>"
            "<tr><td><b>Ctrl+= / Ctrl+- / Ctrl+0</b></td><td>编辑字号放大 / 缩小 / 重置</td></tr>"
            "<tr><td><b>Ctrl+Shift+J / Ctrl+Alt+J</b></td><td>校验 / 格式化 JSON</td></tr>"
            "</table>"));
}

void MainWindow::dragEnterEvent(QDragEnterEvent *event)
{
    if (event->mimeData()->hasUrls()) {
        for (const QUrl &url : event->mimeData()->urls()) {
            if (url.isLocalFile()) {
                event->acceptProposedAction();
                return;
            }
        }
    }
}

void MainWindow::dropEvent(QDropEvent *event)
{
    QStringList paths;
    for (const QUrl &url : event->mimeData()->urls()) {
        if (url.isLocalFile())
            paths.append(url.toLocalFile());
    }
    if (!paths.isEmpty()) {
        openPaths(paths);
        event->acceptProposedAction();
    }
}

} // namespace quillpad

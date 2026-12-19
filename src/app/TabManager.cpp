#include "TabManager.h"

#include "core/DocumentCodec.h"

#include "editor/EditorWidget.h"
#include "editor/SyntaxTheme.h"

#include "preview/PreviewPane.h"

#include <QFileInfo>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QSplitter>
#include <QVBoxLayout>

namespace quillpad {

TabManager::TabManager(QWidget *parent)
    : QTabWidget(parent)
{
    setTabsClosable(true);
    setMovable(true);
    setDocumentMode(true);

    connect(this, &QTabWidget::currentChanged, this, [this](int index) {
        Q_UNUSED(index);
        emit currentEditorChanged(currentEditor());
        Tab *tab = currentTab();
        if (tab && tab->preview->isVisible())
            tab->preview->updateNow(tab->editor->toPlainText());
    });
}

TabManager::~TabManager()
{
    // 析构期间不再向宿主发信号：此时 MainWindow 的成员（信号连接表、查找条等）
    // 已先于子对象被销毁，removeTab 触发的 currentChanged 若继续回调宿主窗口
    // 会造成 use-after-free（Debug 下 abort / Release 下堆损坏）。
    const bool blocked = signalsBlocked();
    blockSignals(true);
    closeAll();
    blockSignals(blocked);
}

int TabManager::addDocument(std::unique_ptr<DocumentCodec> codec, const QString &path)
{
    Tab tab;
    tab.codec = codec.release();
    tab.filePath = path;
    tab.displayName = path.isEmpty() ? QStringLiteral("未命名") : QFileInfo(path).fileName();

    tab.page = new QWidget(this);
    auto *pageLayout = new QVBoxLayout(tab.page);
    pageLayout->setContentsMargins(0, 0, 0, 0);
    pageLayout->setSpacing(0);

    tab.banner = new QFrame(tab.page);
    tab.banner->setObjectName(QStringLiteral("readOnlyBanner"));
    tab.banner->setVisible(false);
    auto *bannerLayout = new QHBoxLayout(tab.banner);
    bannerLayout->setContentsMargins(8, 4, 8, 4);
    bannerLayout->setSpacing(8);
    tab.bannerLabel = new QLabel(tab.banner);
    tab.bannerLabel->setWordWrap(true);
    tab.bannerLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    tab.forceButton = new QPushButton(QStringLiteral("仍然尝试编辑"), tab.banner);
    tab.forceButton->setVisible(false);
    bannerLayout->addWidget(tab.bannerLabel, 1);
    bannerLayout->addWidget(tab.forceButton);

    tab.splitter = new QSplitter(Qt::Horizontal, tab.page);
    tab.editor = new EditorWidget(tab.splitter);
    tab.editor->setEditorFont(m_editorFont);
    tab.editor->setWordWrapEnabled(m_wordWrap);
    tab.preview = new PreviewPane(tab.splitter);
    tab.preview->setZoomPercent(m_previewZoomPercent);   // 新标签继承全局预览缩放
    tab.splitter->addWidget(tab.editor);
    tab.splitter->addWidget(tab.preview);
    tab.splitter->setStretchFactor(0, 3);
    tab.splitter->setStretchFactor(1, 2);
    tab.splitter->setSizes(QList<int>() << 760 << 480);
    tab.preview->setVisible(false);

    pageLayout->addWidget(tab.banner);
    pageLayout->addWidget(tab.splitter, 1);

    // 先放入容器再 addTab，保证 addTab 触发的 currentChanged 能取到数据。
    m_tabs.append(tab);
    const int index = m_tabs.size() - 1;
    addTab(tab.page, tab.displayName);
    setCurrentIndex(index);

    if (!path.isEmpty()) {
        tab.preview->setBaseDirectory(QFileInfo(path).absolutePath());
        tab.editor->applySyntaxForFile(path);
    }

    if (tab.codec->isLargeFile()) {
        tab.editor->setLargeFileMode(true);
        tab.editor->beginBulkAppend();
    } else {
        tab.editor->setPlainText(tab.codec->text());
        tab.editor->document()->setModified(false);
        tab.editor->document()->clearUndoRedoStacks();
    }

    QString reason = tab.codec->readOnlyReason();
    if (!path.isEmpty()) {
        const QFileInfo info(path);
        if (info.exists() && !info.isWritable()) {
            m_tabs[index].filePermissionReadOnly = true;
            reason += (reason.isEmpty() ? QString() : QStringLiteral("\n"))
                    + QStringLiteral("文件为只读（权限不足），Ctrl+S 将转为「另存为」。");
        }
    }
    if (!reason.isEmpty())
        tab.editor->setReadOnlyWithReason(reason);

    // 预览不再强制显示：首次默认隐藏（来自设置），用户可用 F9 打开并记忆。
    if (supportsPreview(index))
        setPreviewVisible(index, m_previewDefaultVisible);

    wireTab(m_tabs[index]);
    updateTabTitle(index);
    return index;
}

int TabManager::addEmptyDocument(const QString &displayName, TextEncoding encoding, EolStyle eol)
{
    auto codec = std::make_unique<DocumentCodec>();
    codec->setPath(QString());
    codec->setEncoding(encoding);
    codec->setDominantEol(eol);
    codec->setDirty(false);

    const int index = addDocument(std::move(codec), QString());
    m_tabs[index].displayName = displayName;
    updateTabTitle(index);
    return index;
}

void TabManager::wireTab(const Tab &tab)
{
    EditorWidget *editor = tab.editor;
    const int index = indexOfEditor(editor);
    if (index < 0)
        return;

    connect(editor, &QPlainTextEdit::modificationChanged, this, [this, editor](bool modified) {
        const int idx = indexOfEditor(editor);
        if (idx < 0)
            return;
        if (m_tabs[idx].codec)
            m_tabs[idx].codec->setDirty(modified);
        updateTabTitle(idx);
        emit modificationChangedForTab(idx, modified);
    });

    connect(editor, &QPlainTextEdit::textChanged, this, [editor, preview = tab.preview]() {
        if (preview->isVisible())
            preview->scheduleUpdate(editor->toPlainText());
    });

    connect(editor, &EditorWidget::extraCursorCountChanged,
            this, &TabManager::extraCursorsChanged);
    connect(editor, &EditorWidget::zoomRequested, this, &TabManager::zoomRequested);

    // 任一分栏内 Ctrl+滚轮/菜单触发的缩放 → 全局一致（早退防重入）。
    connect(tab.preview, &PreviewPane::zoomPercentChanged, this,
            [this, preview = tab.preview](int percent) {
                if (percent == m_previewZoomPercent)
                    return;
                m_previewZoomPercent = percent;
                for (Tab &other : m_tabs) {
                    if (other.preview && other.preview != preview)
                        other.preview->setZoomPercent(percent);
                }
                emit previewZoomChanged(percent);
            });

    connect(editor, &EditorWidget::readOnlyReasonChanged, this, [this, editor](const QString &reason) {
        const int idx = indexOfEditor(editor);
        if (idx < 0)
            return;
        Tab &current = m_tabs[idx];
        if (reason.isEmpty()) {
            current.banner->setVisible(false);
            return;
        }
        current.bannerLabel->setText(reason);
        current.banner->setVisible(true);
    });

    connect(tab.forceButton, &QPushButton::clicked, editor, &EditorWidget::forceEditable);

    showBannerFor(tab);
}

void TabManager::showBannerFor(const Tab &tab)
{
    const QString reason = tab.editor->readOnlyReason();
    if (reason.isEmpty()) {
        tab.banner->setVisible(false);
        return;
    }
    tab.bannerLabel->setText(reason);
    tab.forceButton->setVisible(tab.codec && tab.codec->isLargeFile());
    tab.banner->setVisible(true);
}

TabManager::Tab *TabManager::currentTab()
{
    const int index = currentIndex();
    return index >= 0 && index < m_tabs.size() ? &m_tabs[index] : nullptr;
}

const TabManager::Tab *TabManager::currentTab() const
{
    const int index = currentIndex();
    return index >= 0 && index < m_tabs.size() ? &m_tabs[index] : nullptr;
}

TabManager::Tab *TabManager::tabAt(int index)
{
    return index >= 0 && index < m_tabs.size() ? &m_tabs[index] : nullptr;
}

const TabManager::Tab *TabManager::tabAt(int index) const
{
    return index >= 0 && index < m_tabs.size() ? &m_tabs[index] : nullptr;
}

EditorWidget *TabManager::currentEditor() const
{
    const Tab *tab = currentTab();
    return tab ? tab->editor : nullptr;
}

DocumentCodec *TabManager::currentCodec() const
{
    const Tab *tab = currentTab();
    return tab ? tab->codec : nullptr;
}

EditorWidget *TabManager::editorAt(int index) const
{
    const Tab *tab = tabAt(index);
    return tab ? tab->editor : nullptr;
}

DocumentCodec *TabManager::codecAt(int index) const
{
    const Tab *tab = tabAt(index);
    return tab ? tab->codec : nullptr;
}

QString TabManager::pathAt(int index) const
{
    const Tab *tab = tabAt(index);
    return tab ? tab->filePath : QString();
}

int TabManager::indexOfPath(const QString &path) const
{
    if (path.isEmpty())
        return -1;
    const QString absolute = QFileInfo(path).absoluteFilePath();
    for (int i = 0; i < m_tabs.size(); ++i) {
        if (!m_tabs.at(i).filePath.isEmpty()
            && QFileInfo(m_tabs.at(i).filePath).absoluteFilePath() == absolute)
            return i;
    }
    return -1;
}

int TabManager::indexOfEditor(EditorWidget *editor) const
{
    for (int i = 0; i < m_tabs.size(); ++i) {
        if (m_tabs.at(i).editor == editor)
            return i;
    }
    return -1;
}

void TabManager::updateTabTitle(int index)
{
    Tab *tab = tabAt(index);
    if (!tab)
        return;
    QString title = tab->filePath.isEmpty() ? tab->displayName
                                            : QFileInfo(tab->filePath).fileName();
    if (title.isEmpty())
        title = QStringLiteral("未命名");
    if (tab->editor->document()->isModified())
        title += QStringLiteral(" *");
    setTabText(index, title);
    setTabToolTip(index, tab->filePath.isEmpty() ? tab->displayName : tab->filePath);
}

void TabManager::removeTabAndDelete(int index)
{
    if (index < 0 || index >= m_tabs.size())
        return;
    Tab tab = m_tabs.takeAt(index);
    removeTab(index);
    delete tab.page;
    delete tab.codec;
}

void TabManager::closeAll()
{
    while (m_tabs.size() > 0) {
        Tab tab = m_tabs.takeLast();
        removeTab(m_tabs.size());
        delete tab.page;
        delete tab.codec;
    }
}

bool TabManager::supportsPreview(int index) const
{
    const Tab *tab = tabAt(index);
    if (!tab || tab->filePath.isEmpty())
        return false;
    return syntaxKindForFile(tab->filePath) == SyntaxKind::Markdown && !tab->codec->isLargeFile();
}

bool TabManager::currentSupportsPreview() const
{
    return supportsPreview(currentIndex());
}

void TabManager::setPreviewVisible(int index, bool visible)
{
    Tab *tab = tabAt(index);
    if (!tab)
        return;
    if (visible && !supportsPreview(index))
        return;
    if (!visible)
        tab->preview->cancelPendingUpdate();
    tab->preview->setVisible(visible);
    if (visible) {
        // 折叠后重新展开：若分栏第二列已被压成 0，恢复合适的并排比例。
        const QList<int> sizes = tab->splitter->sizes();
        if (sizes.size() >= 2 && sizes.at(1) <= 0)
            tab->splitter->setSizes(QList<int>() << 760 << 480);
        tab->preview->setDarkTheme(SyntaxTheme::current().isDark);
        tab->preview->updateNow(tab->editor->toPlainText());
    }
    emit previewVisibilityChanged(index, visible);
}

bool TabManager::isPreviewVisible(int index) const
{
    // 语义是"用户显式显隐状态"，与渲染调度用的 isVisible() 分开：
    // 窗口尚未 show 时 isVisible() 恒为 false，但预览可能已处于显示状态。
    const Tab *tab = tabAt(index);
    return tab && !tab->preview->isHidden();
}

void TabManager::setPreviewDefaultVisible(bool visible)
{
    m_previewDefaultVisible = visible;
}

void TabManager::setPreviewZoomAll(int percent)
{
    const int clamped = qBound(PreviewPane::kMinZoomPercent, percent,
                               PreviewPane::kMaxZoomPercent);
    if (clamped == m_previewZoomPercent)
        return;
    m_previewZoomPercent = clamped;
    for (Tab &tab : m_tabs) {
        if (tab.preview)
            tab.preview->setZoomPercent(clamped);   // 各 pane 的信号被早退拦下
    }
    emit previewZoomChanged(clamped);
}

void TabManager::applyEditorStyle(const QFont &font)
{
    m_editorFont = font;
    for (Tab &tab : m_tabs)
        tab.editor->setEditorFont(font);
}

void TabManager::setWordWrapForAll(bool on)
{
    m_wordWrap = on;
    for (Tab &tab : m_tabs)
        tab.editor->setWordWrapEnabled(on);
}

void TabManager::refreshTheme()
{
    for (Tab &tab : m_tabs) {
        tab.editor->refreshTheme();
        tab.preview->setDarkTheme(SyntaxTheme::current().isDark);
    }
}

void TabManager::setPreviewDark(bool dark)
{
    for (Tab &tab : m_tabs)
        tab.preview->setDarkTheme(dark);
}

void TabManager::updateAllPreviews()
{
    for (Tab &tab : m_tabs) {
        if (tab.preview->isVisible())
            tab.preview->updateNow(tab.editor->toPlainText());
    }
}

QVector<EditorWidget *> TabManager::editors() const
{
    QVector<EditorWidget *> result;
    result.reserve(m_tabs.size());
    for (const Tab &tab : m_tabs)
        result.append(tab.editor);
    return result;
}

} // namespace quillpad

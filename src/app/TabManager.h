#pragma once

#include "core/EolDetector.h"
#include "core/Encoding.h"
#include "core/OpenOutcome.h"

#include <QFont>
#include <QTabWidget>
#include <QVector>

#include <memory>

class QFrame;
class QLabel;
class QPushButton;
class QSplitter;

namespace quillpad {

class DocumentCodec;
class EditorWidget;
class PreviewPane;

// 多标签管理：每个标签 = 只读横幅 + 编辑器 + 可折叠预览。
// 负责文档内容装载、标题/dirty、只读横幅、预览联动。
class TabManager : public QTabWidget
{
    Q_OBJECT

public:
    struct Tab {
        EditorWidget *editor = nullptr;
        PreviewPane *preview = nullptr;
        QWidget *page = nullptr;
        QSplitter *splitter = nullptr;
        QFrame *banner = nullptr;
        QLabel *bannerLabel = nullptr;
        QPushButton *forceButton = nullptr;
        DocumentCodec *codec = nullptr;   // 由本类拥有
        QString filePath;
        QString displayName;
        bool mixedEolConfirmed = false;
        bool filePermissionReadOnly = false;
    };

    explicit TabManager(QWidget *parent = nullptr);
    ~TabManager() override;

    int addDocument(std::unique_ptr<DocumentCodec> codec, const QString &path);
    int addEmptyDocument(const QString &displayName, TextEncoding encoding, EolStyle eol);

    Tab *currentTab();
    const Tab *currentTab() const;
    Tab *tabAt(int index);
    const Tab *tabAt(int index) const;

    EditorWidget *currentEditor() const;
    DocumentCodec *currentCodec() const;
    EditorWidget *editorAt(int index) const;
    DocumentCodec *codecAt(int index) const;
    QString pathAt(int index) const;

    int indexOfPath(const QString &path) const;
    int indexOfEditor(EditorWidget *editor) const;

    void updateTabTitle(int index);
    void removeTabAndDelete(int index);
    void closeAll();

    bool supportsPreview(int index) const;
    bool currentSupportsPreview() const;
    void setPreviewVisible(int index, bool visible);
    bool isPreviewVisible(int index) const;

    // 新标签的预览显隐默认值（来自持久化设置）与全局预览缩放。
    void setPreviewDefaultVisible(bool visible);
    bool previewDefaultVisible() const { return m_previewDefaultVisible; }
    void setPreviewZoomAll(int percent);
    int previewZoomPercent() const { return m_previewZoomPercent; }

    void applyEditorStyle(const QFont &font);
    void setWordWrapForAll(bool on);
    void refreshTheme();
    void setPreviewDark(bool dark);
    void updateAllPreviews();

    QVector<EditorWidget *> editors() const;

signals:
    void currentEditorChanged(EditorWidget *editor);
    void modificationChangedForTab(int index, bool modified);
    void extraCursorsChanged(int count);
    void zoomRequested(int delta);
    void previewVisibilityChanged(int index, bool visible);
    void previewZoomChanged(int percent);

private:
    void wireTab(const Tab &tab);
    void showBannerFor(const Tab &tab);

    QVector<Tab> m_tabs;
    QFont m_editorFont;
    bool m_wordWrap = false;
    bool m_previewDefaultVisible = false;
    int m_previewZoomPercent = 100;
};

} // namespace quillpad

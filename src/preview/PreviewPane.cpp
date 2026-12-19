#include "PreviewPane.h"

#include "Md4cBridge.h"

#include "../core/LargeFilePolicy.h"

#include <QDir>
#include <QEvent>
#include <QLabel>
#include <QScrollBar>
#include <QTextBrowser>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>
#include <QWheelEvent>

namespace quillpad {

PreviewPane::PreviewPane(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("previewPane"));

    m_title = new QLabel(QStringLiteral("Markdown 预览"), this);
    m_title->setObjectName(QStringLiteral("previewTitle"));
    m_hint = new QLabel(QStringLiteral("只读预览，编辑内容不会回写"), this);
    m_hint->setObjectName(QStringLiteral("previewHint"));

    m_browser = new QTextBrowser(this);
    m_browser->setOpenExternalLinks(false);
    m_browser->setOpenLinks(false);
    m_browser->setFrameShape(QFrame::NoFrame);

    // 预览内 Ctrl+滚轮 = 整篇缩放（接管 QTextBrowser 只改默认字体的默认行为）；
    // 编辑器内的 Ctrl+滚轮走 EditorWidget 自己的字号逻辑，互不影响。
    m_browser->viewport()->installEventFilter(this);

    m_debounce = new QTimer(this);
    m_debounce->setSingleShot(true);
    m_debounce->setInterval(150);
    connect(m_debounce, &QTimer::timeout, this, [this]() { render(m_pending); });

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(8, 8, 8, 8);
    layout->setSpacing(4);
    layout->addWidget(m_title);
    layout->addWidget(m_hint);
    layout->addWidget(m_browser, 1);

    showPlaceholder(QStringLiteral("打开 Markdown 文件后，预览会显示在这里。"));
}

void PreviewPane::setDarkTheme(bool dark)
{
    m_dark = dark;
    if (!m_lastBody.isEmpty()) {
        // 已有渲染结果：用缓存 body 换主题，不重跑 md4c。
        rerenderHtml(m_browser->verticalScrollBar()->value());
    } else if (!m_lastMarkdown.isEmpty()) {
        render(m_lastMarkdown);
    } else {
        showPlaceholder(QStringLiteral("打开 Markdown 文件后，预览会显示在这里。"));
    }
}

void PreviewPane::setZoomPercent(int percent)
{
    const int clamped = qBound(kMinZoomPercent, percent, kMaxZoomPercent);
    if (clamped == m_zoomPercent)
        return;
    m_zoomPercent = clamped;
    if (!m_lastBody.isEmpty())
        rerenderHtml(m_browser->verticalScrollBar()->value());
    emit zoomPercentChanged(m_zoomPercent);
}

void PreviewPane::cancelPendingUpdate()
{
    m_debounce->stop();
}

void PreviewPane::setBaseDirectory(const QString &directory)
{
    if (directory.isEmpty()) {
        m_browser->setSearchPaths(QStringList());
        m_browser->document()->setBaseUrl(QUrl());
        return;
    }
    const QDir dir(directory);
    m_browser->setSearchPaths(QStringList() << dir.absolutePath());
    m_browser->document()->setBaseUrl(QUrl::fromLocalFile(dir.absolutePath() + QLatin1Char('/')));
}

void PreviewPane::scheduleUpdate(const QString &markdown)
{
    m_pending = markdown;
    m_debounce->start();
}

void PreviewPane::updateNow(const QString &markdown)
{
    m_debounce->stop();
    m_pending = markdown;
    render(markdown);
}

void PreviewPane::showPlaceholder(const QString &text)
{
    m_lastMarkdown.clear();
    m_lastBody.clear();
    const QString html = QStringLiteral("<html><body style=\"color:#888; font-family:'Microsoft YaHei UI';"
                                       " font-size:11pt; padding:24px;\"><p>%1</p></body></html>")
                             .arg(text.toHtmlEscaped());
    m_browser->setHtml(html);
}

void PreviewPane::render(const QString &markdown)
{
    m_lastMarkdown = markdown;

    if (markdown.toUtf8().size() > LargeFilePolicy::kMaxPreviewBytes) {
        // 预览面板保持可见，但只渲染这条占位提示；再次开启预览也不会绕过上限，
        // 因此文案不能说"可再次开启"。
        showPlaceholder(QStringLiteral("文档超过 2 MB，仅显示占位提示以保性能（关闭预览可释放空间）。"));
        return;
    }

    m_lastBody = Md4cBridge::toHtml(markdown);
    // 不做滚动同步，但保留大致滚动位置，避免每次按键预览都跳回顶部。
    rerenderHtml(m_browser->verticalScrollBar()->value());
}

void PreviewPane::rerenderHtml(int scrollValue)
{
    m_browser->setHtml(Md4cBridge::wrapDocument(m_lastBody, m_dark, m_zoomPercent));
    m_browser->verticalScrollBar()->setValue(scrollValue);
}

bool PreviewPane::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_browser->viewport() && event->type() == QEvent::Wheel) {
        auto *wheel = static_cast<QWheelEvent *>(event);
        if (wheel->modifiers() & Qt::ControlModifier) {
            const int steps = wheel->angleDelta().y() / 120;
            if (steps != 0)
                setZoomPercent(m_zoomPercent + steps * kZoomStepPercent);
            return true;   // 必须消费，阻止 QTextBrowser 默认的字体缩放/滚动
        }
    }
    return QWidget::eventFilter(watched, event);
}

} // namespace quillpad

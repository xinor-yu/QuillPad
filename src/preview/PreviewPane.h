#pragma once

#include <QString>
#include <QWidget>

class QEvent;
class QLabel;
class QTextBrowser;
class QTimer;

namespace quillpad {

// 右侧可折叠的只读预览：150 ms 防抖、主题 CSS、本地相对路径图片。
// 预览永不回流到编辑器缓冲区（3.4 的安全边界）。
// 缩放：Ctrl+滚轮或菜单（查看 → 预览缩放）整篇等比缩放 50%–300%。
class PreviewPane : public QWidget
{
    Q_OBJECT

public:
    static constexpr int kMinZoomPercent = 50;
    static constexpr int kMaxZoomPercent = 300;
    static constexpr int kZoomStepPercent = 10;

    explicit PreviewPane(QWidget *parent = nullptr);

    void setDarkTheme(bool dark);
    void setBaseDirectory(const QString &directory);
    void scheduleUpdate(const QString &markdown);
    void updateNow(const QString &markdown);
    void showPlaceholder(const QString &text);
    void cancelPendingUpdate();   // 预览隐藏时停掉 150 ms 防抖

    void setZoomPercent(int percent);   // clamp 后重渲染并 emit
    int zoomPercent() const { return m_zoomPercent; }

    QTextBrowser *browser() const { return m_browser; }

signals:
    void zoomPercentChanged(int percent);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    void render(const QString &markdown);
    void rerenderHtml(int scrollValue);   // 用缓存 body，不重跑 md4c

    QLabel *m_title = nullptr;
    QLabel *m_hint = nullptr;
    QTextBrowser *m_browser = nullptr;
    QTimer *m_debounce = nullptr;
    QString m_pending;
    QString m_lastMarkdown;
    QString m_lastBody;
    bool m_dark = false;
    int m_zoomPercent = 100;
};

} // namespace quillpad

#include <QtTest>

#include "app/MainWindow.h"
#include "app/TabManager.h"
#include "core/DocumentCodec.h"
#include "editor/EditorWidget.h"
#include "editor/FindBar.h"
#include "preview/PreviewPane.h"

#include <QAction>
#include <QDir>
#include <QFile>
#include <QLabel>
#include <QLineEdit>
#include <QSettings>
#include <QStatusBar>
#include <QTemporaryDir>
#include <QTextBrowser>
#include <QTextCursor>

using namespace quillpad;

namespace {

// 预览相关设置跨用例隔离：每个用例显式写入期望值，避免上一个用例残留。
void resetPreviewSettings(bool visible, int zoomPercent)
{
    QSettings settings;
    settings.setValue(QStringLiteral("preview/visible"), visible);
    settings.setValue(QStringLiteral("preview/zoomPercent"), zoomPercent);
    settings.sync();
}

QString writeUtf8File(const QTemporaryDir &dir, const QString &name, const QString &text)
{
    const QString path = dir.filePath(name);
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly))
        return QString();
    file.write(text.toUtf8());
    file.close();
    return path;
}

} // namespace

class TestMainWindow : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void savePreservesBomAndEol();
    void binaryFileOpensReadOnly();
    void searchUpdatesStatus();
    void previewHiddenByDefault();
    void previewToggleF9AndPersist();
    void previewZoomPersistAndNoEditorFontChange();
    void previewDoesNotMutateBuffer();
    void dirtyClosePromptsCannotBeTestedHeadless() {}
};

void TestMainWindow::initTestCase()
{
    // 隔离 QSettings：不污染真实用户配置（注册表/INI 均指向临时目录）。
    QCoreApplication::setOrganizationName(QStringLiteral("QuillPad-Test"));
    QCoreApplication::setApplicationName(QStringLiteral("TextEditorTest"));
    QSettings::setDefaultFormat(QSettings::IniFormat);
    const QString settingsDir = QDir::tempPath() + QStringLiteral("/quillpad-test-settings");
    QDir().mkpath(settingsDir);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, settingsDir);
}

void TestMainWindow::savePreservesBomAndEol()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("中文 保存.txt"));

    QByteArray original;
    original.append(QByteArray("\xEF\xBB\xBF", 3));      // UTF-8 BOM
    original.append(QStringLiteral("hello").toUtf8());
    original.append("\r\n");
    original.append(QStringLiteral("second line").toUtf8());

    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    QCOMPARE(file.write(original), qint64(original.size()));
    file.close();

    MainWindow window;
    window.setStartupOptions(false, false);   // 不恢复会话、不加载插件
    window.setStartupPaths(QStringList() << path);
    window.initializeAfterShow();

    auto *editor = window.findChild<EditorWidget *>();
    QVERIFY(editor != nullptr);
    QCOMPARE(editor->toPlainText(), QStringLiteral("hello\nsecond line"));

    // 编辑并保存
    QTextCursor cursor(editor->document());
    cursor.movePosition(QTextCursor::End);
    cursor.insertText(QStringLiteral("\n第三行"));
    editor->document()->setModified(true);

    QAction *saveAction = window.findChild<QAction *>(QStringLiteral("file.save"));
    QVERIFY(saveAction != nullptr);
    saveAction->trigger();

    DocumentCodec check;
    QString error;
    QVERIFY2(check.loadFromFile(path, &error), qPrintable(error));
    QCOMPARE(int(check.encoding()), int(TextEncoding::Utf8Bom));
    QVERIFY(check.hadBom());
    QCOMPARE(int(check.dominantEol()), int(EolStyle::Crlf));
    QCOMPARE(check.text(), QStringLiteral("hello\nsecond line\n第三行"));

    // 文件字节层面也验证：BOM 保留、换行统一为 CRLF
    QFile saved(path);
    QVERIFY(saved.open(QIODevice::ReadOnly));
    const QByteArray bytes = saved.readAll();
    QVERIFY(bytes.startsWith(QByteArray("\xEF\xBB\xBF", 3)));
    QVERIFY(bytes.contains(QByteArray("\xE7\xAC\xAC\xE4\xB8\x89\xE8\xA1\x8C").prepend("\r\n")));
}

void TestMainWindow::binaryFileOpensReadOnly()
{
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("binary.dat"));
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(QByteArray("MZ\x90\x00\x03\x00\x00\x00binary", 16));
    file.close();

    MainWindow window;
    window.setStartupOptions(false, false);
    window.setStartupPaths(QStringList() << path);
    window.initializeAfterShow();

    auto *editor = window.findChild<EditorWidget *>();
    QVERIFY(editor != nullptr);
    QVERIFY(editor->isReadOnly());
    QVERIFY(!editor->readOnlyReason().isEmpty());
}

void TestMainWindow::searchUpdatesStatus()
{
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("search.md"));
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(QStringLiteral("# Markdown\n\nMarkdown markdown MARKDOWN\n").toUtf8());
    file.close();

    MainWindow window;
    window.setStartupOptions(false, false);
    window.setStartupPaths(QStringList() << path);
    window.initializeAfterShow();

    auto *findBar = window.findChild<FindBar *>();
    QVERIFY(findBar != nullptr);
    findBar->setVisible(true);
    auto *searchEdit = findBar->findChild<QLineEdit *>(QStringLiteral("findSearchEdit"));
    auto *statusLabel = findBar->findChild<QLabel *>(QStringLiteral("findStatus"));
    QVERIFY(searchEdit != nullptr);
    QVERIFY(statusLabel != nullptr);

    searchEdit->setFocus();
    QTest::keyClicks(searchEdit, QStringLiteral("Markdown"));
    QTRY_VERIFY_WITH_TIMEOUT(
        statusLabel->text().contains(QStringLiteral("处"))
            || statusLabel->text().contains(QStringLiteral("未找到")),
        3000);
    QVERIFY2(statusLabel->text().contains(QStringLiteral("4")), qPrintable(statusLabel->text()));
}

void TestMainWindow::previewHiddenByDefault()
{
    resetPreviewSettings(false, 100);
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = writeUtf8File(dir, QStringLiteral("hidden.md"),
                                       QStringLiteral("# 标题\n\n正文\n"));
    QVERIFY(!path.isEmpty());

    MainWindow window;
    window.setStartupOptions(false, false);
    window.setStartupPaths(QStringList() << path);
    window.initializeAfterShow();

    auto *tabs = window.findChild<TabManager *>();
    QVERIFY(tabs != nullptr);
    const int index = tabs->currentIndex();
    QVERIFY(index >= 0);
    QVERIFY(!tabs->isPreviewVisible(index));

    auto *preview = window.findChild<PreviewPane *>();
    QVERIFY(preview != nullptr);
    QVERIFY(preview->isHidden());

    QAction *previewAction = window.findChild<QAction *>(QStringLiteral("view.preview"));
    QVERIFY(previewAction != nullptr);
    QVERIFY(previewAction->isEnabled());
    QVERIFY(!previewAction->isChecked());
}

void TestMainWindow::previewToggleF9AndPersist()
{
    resetPreviewSettings(false, 100);
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = writeUtf8File(dir, QStringLiteral("toggle.md"),
                                       QStringLiteral("# 标题\n\n~~删除线~~\n"));
    QVERIFY(!path.isEmpty());

    MainWindow window;
    window.setStartupOptions(false, false);
    window.setStartupPaths(QStringList() << path);
    window.initializeAfterShow();

    auto *tabs = window.findChild<TabManager *>();
    QVERIFY(tabs != nullptr);
    const int index = tabs->currentIndex();
    QVERIFY(index >= 0);

    QAction *previewAction = window.findChild<QAction *>(QStringLiteral("view.preview"));
    QVERIFY(previewAction != nullptr);
    const QList<QKeySequence> shortcuts = previewAction->shortcuts();
    QVERIFY2(shortcuts.contains(QKeySequence(QStringLiteral("F9"))),
             qPrintable(QStringLiteral("shortcuts 数量 %1").arg(shortcuts.size())));
    QVERIFY(shortcuts.contains(QKeySequence(QStringLiteral("Ctrl+Shift+P"))));

    QVERIFY(!tabs->isPreviewVisible(index));
    previewAction->trigger();
    QVERIFY(tabs->isPreviewVisible(index));
    {
        QSettings settings;
        QCOMPARE(settings.value(QStringLiteral("preview/visible")).toBool(), true);
    }

    // 记忆：同一个 QSettings 下新窗口打开 md 直接显示预览。
    MainWindow second;
    second.setStartupOptions(false, false);
    second.setStartupPaths(QStringList() << path);
    second.initializeAfterShow();
    auto *secondTabs = second.findChild<TabManager *>();
    QVERIFY(secondTabs != nullptr);
    QVERIFY(secondTabs->isPreviewVisible(secondTabs->currentIndex()));
}

void TestMainWindow::previewZoomPersistAndNoEditorFontChange()
{
    resetPreviewSettings(true, 100);
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = writeUtf8File(dir, QStringLiteral("zoom.md"),
                                       QStringLiteral("# 标题\n\n正文\n"));
    QVERIFY(!path.isEmpty());

    MainWindow window;
    window.setStartupOptions(false, false);
    window.setStartupPaths(QStringList() << path);
    window.initializeAfterShow();
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

    auto *tabs = window.findChild<TabManager *>();
    QVERIFY(tabs != nullptr);
    QVERIFY(tabs->isPreviewVisible(tabs->currentIndex()));
    QCOMPARE(tabs->previewZoomPercent(), 100);

    auto *editor = window.findChild<EditorWidget *>();
    QVERIFY(editor != nullptr);
    const int editorFontBefore = editor->font().pointSize();

    QAction *zoomIn = window.findChild<QAction *>(QStringLiteral("view.previewZoomIn"));
    QVERIFY(zoomIn != nullptr);
    QVERIFY(zoomIn->isEnabled());
    zoomIn->trigger();

    QCOMPARE(tabs->previewZoomPercent(), 110);
    {
        QSettings settings;
        QCOMPARE(settings.value(QStringLiteral("preview/zoomPercent")).toInt(), 110);
    }
    // 预览缩放不得改动编辑器字号。
    QCOMPARE(editor->font().pointSize(), editorFontBefore);
    QVERIFY2(window.statusBar()->currentMessage().contains(QStringLiteral("预览缩放")),
             qPrintable(window.statusBar()->currentMessage()));

    QAction *zoomReset = window.findChild<QAction *>(QStringLiteral("view.previewZoomReset"));
    QVERIFY(zoomReset != nullptr);
    zoomReset->trigger();
    QCOMPARE(tabs->previewZoomPercent(), 100);
}

void TestMainWindow::previewDoesNotMutateBuffer()
{
    resetPreviewSettings(true, 100);
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = writeUtf8File(dir, QStringLiteral("mutate.md"),
                                       QStringLiteral("# 标题\n\n原始正文\n"));
    QVERIFY(!path.isEmpty());

    MainWindow window;
    window.setStartupOptions(false, false);
    window.setStartupPaths(QStringList() << path);
    window.initializeAfterShow();
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

    auto *tabs = window.findChild<TabManager *>();
    QVERIFY(tabs != nullptr);
    QVERIFY(tabs->isPreviewVisible(tabs->currentIndex()));
    auto *editor = window.findChild<EditorWidget *>();
    QVERIFY(editor != nullptr);
    auto *preview = window.findChild<PreviewPane *>();
    QVERIFY(preview != nullptr);
    QVERIFY(preview->browser()->toPlainText().contains(QStringLiteral("原始正文")));

    QTextCursor cursor(editor->document());
    cursor.movePosition(QTextCursor::End);
    cursor.insertText(QStringLiteral("新增行"));

    const QString expected = QStringLiteral("# 标题\n\n原始正文\n新增行");
    // 150 ms 防抖后预览应包含新输入。
    QTRY_VERIFY_WITH_TIMEOUT(
        preview->browser()->toPlainText().contains(QStringLiteral("新增行")), 3000);
    // 预览渲染不得回流修改编辑器缓冲区。
    QCOMPARE(editor->toPlainText(), expected);
}

QTEST_MAIN(TestMainWindow)
#include "tst_mainwindow.moc"

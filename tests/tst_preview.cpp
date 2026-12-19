#include <QtTest>

#include "app/TabManager.h"
#include "core/DocumentCodec.h"
#include "core/LargeFilePolicy.h"
#include "preview/Md4cBridge.h"
#include "preview/PreviewPane.h"

#include <QApplication>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFont>
#include <QSplitter>
#include <QTemporaryDir>
#include <QTextBlock>
#include <QTextBrowser>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextFragment>
#include <QTextLayout>
#include <QWheelEvent>

#include <memory>

using namespace quillpad;

namespace {

// 测试 exe 在 <root>/build/tests/<Config>/ 下，上三级即项目根。
QString projectRoot()
{
    QDir dir(QCoreApplication::applicationDirPath());
    dir.cdUp();
    dir.cdUp();
    dir.cdUp();
    return dir.absolutePath();
}

QString sampleFixturePath()
{
    return QDir(projectRoot()).absoluteFilePath(QStringLiteral("tests/fixtures/sample.md"));
}

// 用字符格式反查"某段文字的实际字号"（pt）。
// 以文本片段（QTextFragment）的字符格式为准：块字符格式可能只是 CSS 落下的
// 无效值（Qt 对 h1–h6 的布局字号另算），只看块格式会漏掉"标题不缩放"这类缺陷。
qreal pointSizeAt(QTextDocument *doc, const QString &needle)
{
    if (!doc || needle.isEmpty())
        return -1.0;
    for (QTextBlock block = doc->begin(); block.isValid(); block = block.next()) {
        for (auto it = block.begin(); !it.atEnd(); ++it) {
            const QTextFragment fragment = it.fragment();
            if (fragment.isValid() && fragment.text().contains(needle))
                return fragment.charFormat().fontPointSize();
        }
    }
    return -1.0;
}

// 某段文字所在块的首行行高（px）：反映实际渲染字号，能抓住"格式是 40pt
// 但 Qt 按默认字体布局"的假修复。
qreal lineHeightAt(QTextDocument *doc, const QString &needle)
{
    if (!doc || needle.isEmpty())
        return -1.0;
    for (QTextBlock block = doc->begin(); block.isValid(); block = block.next()) {
        if (!block.text().contains(needle))
            continue;
        if (block.layout() && block.layout()->lineCount() > 0)
            return block.layout()->lineAt(0).height();
        return -1.0;
    }
    return -1.0;
}

void sendWheel(QWidget *target, int angleDeltaY, bool ctrl)
{
    QWheelEvent event(QPointF(20, 20), QPointF(20, 20), QPoint(), QPoint(0, angleDeltaY),
                      Qt::NoButton,
                      ctrl ? Qt::KeyboardModifiers(Qt::ControlModifier)
                           : Qt::KeyboardModifiers(),
                      Qt::ScrollUpdate, false);
    QCoreApplication::sendEvent(target, &event);
}

bool writeBytes(const QString &path, const QByteArray &bytes)
{
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly))
        return false;
    const bool ok = file.write(bytes) == bytes.size();
    file.close();
    return ok;
}

} // namespace

class TestPreview : public QObject
{
    Q_OBJECT

private slots:
    void strikethroughRendered();
    void strikethroughNested();
    void strikethroughCodeLiteral();
    void footnoteInPlaceOrder();
    void footnoteAtDocStartAndEnd();
    void footnoteMultipleDefinitions();
    void footnoteUnreferencedDropped();
    void footnoteInsideFenceUntouched();
    void footnoteFenceAfterHeading();
    void previewZoomCssScalesAll();
    void previewZoomUniformRender();
    void previewZoomHeadingUsesInlineStyle();
    void previewZoomHeadingRenders();
    void previewCtrlWheelZooms();
    void previewLargeDocumentPlaceholder();
    void tabManagerPreviewVisibility();
    void sampleFixtureFootnoteOrder();
    void evidenceScreenshots();
};

void TestPreview::strikethroughRendered()
{
    const QString html = Md4cBridge::toHtml(QStringLiteral("~~删除线~~ 与普通文字"));
    QVERIFY2(html.contains(QStringLiteral("<s>删除线</s>")), qPrintable(html));
    QVERIFY(!html.contains(QStringLiteral("<del>")));
    QVERIFY(!html.contains(QStringLiteral("</del>")));

    QTextDocument doc;
    doc.setHtml(Md4cBridge::wrapDocument(html, false));
    const int pos = doc.toPlainText().indexOf(QStringLiteral("删除线"));
    QVERIFY(pos >= 0);
    QTextCursor cursor(&doc);
    cursor.setPosition(pos + 1);
    QVERIFY(cursor.charFormat().fontStrikeOut());
}

void TestPreview::strikethroughNested()
{
    // 嵌套强调 + 标题 + 表格内删除线都要生效。
    const QString html = Md4cBridge::toHtml(QStringLiteral(
        "# ~~标题删除线~~\n\n"
        "~~**粗**~~\n\n"
        "| 列 | 值 |\n| --- | --- |\n| ~~表格删除线~~ | x |\n"));
    QVERIFY2(html.contains(QStringLiteral("<h1><s>标题删除线</s></h1>")), qPrintable(html));
    QVERIFY(html.contains(QStringLiteral("<s>表格删除线</s>")));
    QVERIFY(html.contains(QStringLiteral("<s><strong>粗</strong></s>")));

    QTextDocument doc;
    doc.setHtml(Md4cBridge::wrapDocument(html, false));
    const int pos = doc.toPlainText().indexOf(QStringLiteral("粗"));
    QVERIFY(pos >= 0);
    QTextCursor cursor(&doc);
    cursor.setPosition(pos + 1);
    QVERIFY(cursor.charFormat().fontStrikeOut());
    QVERIFY(cursor.charFormat().fontWeight() >= QFont::Bold);
}

void TestPreview::strikethroughCodeLiteral()
{
    const QString html = Md4cBridge::toHtml(QStringLiteral("```\n~~x~~\n```\n"));
    QVERIFY2(html.contains(QStringLiteral("~~x~~")), qPrintable(html));
    QVERIFY(!html.contains(QStringLiteral("<s>")));
    QVERIFY(!html.contains(QStringLiteral("<del>")));
}

void TestPreview::footnoteInPlaceOrder()
{
    // 复刻用户样例场景：定义之后还有 ***aaa*** / hhhhhh，期望脚注显示在它们之前。
    const QString md = QStringLiteral(
        "引用[^1] + nnnnn\n\n"
        "[^1]: 脚注内容。\n\n"
        "***aaa***\n"
        "hhhhhh\n");
    const QString html = Md4cBridge::toHtml(md);

    const int sectionPos = html.indexOf(QStringLiteral("<section class=\"footnotes\">"));
    const int notePos = html.indexOf(QStringLiteral("脚注内容"));
    const int aaaPos = html.indexOf(QStringLiteral("aaa"));
    const int hhhPos = html.indexOf(QStringLiteral("hhhhhh"));
    QVERIFY2(sectionPos >= 0, qPrintable(html));
    QVERIFY(notePos > sectionPos);
    QVERIFY2(aaaPos > notePos, qPrintable(html));
    QVERIFY(hhhPos > aaaPos);
    QVERIFY(html.contains(QStringLiteral("<sup><a href=\"#fn-1\"")));
    QVERIFY(html.contains(QStringLiteral("<hr>")));
    QVERIFY(!html.contains(QStringLiteral("quillpadfnmark")));
}

void TestPreview::footnoteAtDocStartAndEnd()
{
    // 定义在文首：脚注块跟随首个定义，仍在引用之前。
    const QString startMd = QStringLiteral("[^1]: 文首定义。\n\n引用[^1]\n");
    const QString startHtml = Md4cBridge::toHtml(startMd);
    const int startDef = startHtml.indexOf(QStringLiteral("文首定义"));
    const int startRef = startHtml.indexOf(QStringLiteral("引用"));
    QVERIFY2(startDef >= 0, qPrintable(startHtml));
    QVERIFY(startRef > startDef);
    QVERIFY(!startHtml.contains(QStringLiteral("quillpadfnmark")));

    // 定义在文末：脚注块在文末，引用在前。
    const QString endMd = QStringLiteral("引用[^1]\n\n[^1]: 文末定义。\n");
    const QString endHtml = Md4cBridge::toHtml(endMd);
    const int endRef = endHtml.indexOf(QStringLiteral("引用"));
    const int endDef = endHtml.indexOf(QStringLiteral("文末定义"));
    QVERIFY2(endRef >= 0, qPrintable(endHtml));
    QVERIFY(endDef > endRef);
    QVERIFY(endHtml.trimmed().endsWith(QStringLiteral("</section>")));
}

void TestPreview::footnoteMultipleDefinitions()
{
    const QString md = QStringLiteral(
        "引用一[^1] 引用二[^2]\n\n"
        "[^1]: 定义一。\n"
        "[^2]: 定义二。\n\n"
        "尾部正文\n");
    const QString html = Md4cBridge::toHtml(md);
    const int li1 = html.indexOf(QStringLiteral("<li id=\"fn-1\">"));
    const int li2 = html.indexOf(QStringLiteral("<li id=\"fn-2\">"));
    const int tail = html.indexOf(QStringLiteral("尾部正文"));
    QVERIFY2(li1 >= 0, qPrintable(html));
    QVERIFY(li2 > li1);
    QVERIFY2(tail > li2, qPrintable(html));
    QVERIFY(html.indexOf(QStringLiteral("定义一。")) < html.indexOf(QStringLiteral("定义二。")));
}

void TestPreview::footnoteUnreferencedDropped()
{
    const QString html = Md4cBridge::toHtml(QStringLiteral("正文内容\n\n[^1]: 未引用定义。\n"));
    QVERIFY(html.contains(QStringLiteral("正文内容")));
    QVERIFY(!html.contains(QStringLiteral("未引用定义")));
    QVERIFY(!html.contains(QStringLiteral("<section")));
    QVERIFY(!html.contains(QStringLiteral("quillpadfnmark")));
}

void TestPreview::footnoteInsideFenceUntouched()
{
    const QString md = QStringLiteral(
        "```text\n"
        "[^1]: 代码内定义\n"
        "~~代码内删除线~~\n"
        "```\n\n"
        "引用[^1]\n\n"
        "[^1]: 真定义。\n");
    const QString html = Md4cBridge::toHtml(md);
    // 围栏内的 [^1]: 不当脚注、~~ 不当删除线。
    QVERIFY(html.contains(QStringLiteral("代码内定义")));
    QVERIFY(html.contains(QStringLiteral("~~代码内删除线~~")));
    QVERIFY(!html.contains(QStringLiteral("<s>")));
    QVERIFY(html.indexOf(QStringLiteral("代码内定义"))
            < html.indexOf(QStringLiteral("<section class=\"footnotes\">")));
    QVERIFY(html.contains(QStringLiteral("真定义")));
    QVERIFY(!html.contains(QStringLiteral("quillpadfnmark")));
}

void TestPreview::footnoteFenceAfterHeading()
{
    // F1 回归：围栏紧贴标题（无空行）时，围栏内的 "[^1]:" 不是脚注定义，
    // 也不能因为占位符被吞进代码块而污染代码内容。
    const QString md = QStringLiteral(
        "# 标题\n"
        "```text\n"
        "\n"
        "[^1]: 代码内假定义\n"
        "```\n"
        "\n"
        "正文引用[^2]\n"
        "\n"
        "[^2]: 真定义。\n"
        "\n"
        "尾部正文\n");
    const QString html = Md4cBridge::toHtml(md);

    QVERIFY2(html.contains(QStringLiteral("代码内假定义")), qPrintable(html));
    const int preBegin = html.indexOf(QStringLiteral("<pre><code"));
    QVERIFY(preBegin >= 0);
    const int preEnd = html.indexOf(QStringLiteral("</code></pre>"), preBegin);
    QVERIFY(preEnd > preBegin);
    const QString codeBlock = html.mid(preBegin, preEnd - preBegin);
    QVERIFY2(codeBlock.contains(QStringLiteral("\n[^1]: 代码内假定义\n")), qPrintable(codeBlock));
    QVERIFY2(!codeBlock.contains(QStringLiteral("\n\n\n[^1]")), qPrintable(codeBlock));

    const int definitionPos = html.indexOf(QStringLiteral("真定义"));
    const int tailPos = html.indexOf(QStringLiteral("尾部正文"));
    QVERIFY2(definitionPos >= 0, qPrintable(html));
    QVERIFY2(tailPos > definitionPos, qPrintable(html));   // 真脚注移到尾部正文之前
    QVERIFY(!html.contains(QStringLiteral("quillpadfnmark")));
}

void TestPreview::previewZoomCssScalesAll()
{
    const QString css100 = Md4cBridge::cssForTheme(false, 100);
    QVERIFY2(css100.contains(QStringLiteral("11pt")), qPrintable(css100));
    QVERIFY(css100.contains(QStringLiteral("20pt")));

    const QString css150 = Md4cBridge::cssForTheme(false, 150);
    QVERIFY2(css150.contains(QStringLiteral("17pt")), qPrintable(css150));
    QVERIFY(css150.contains(QStringLiteral("30pt")));

    // 非法/越界值按 50–300 clamp。
    QCOMPARE(Md4cBridge::cssForTheme(false, 0), Md4cBridge::cssForTheme(false, 50));
    QCOMPARE(Md4cBridge::cssForTheme(false, 500), Md4cBridge::cssForTheme(false, 300));
    QCOMPARE(Md4cBridge::cssForTheme(false, -10), Md4cBridge::cssForTheme(false, 50));
    QCOMPARE(Md4cBridge::wrapDocument(QStringLiteral("<p>x</p>"), false),
             Md4cBridge::wrapDocument(QStringLiteral("<p>x</p>"), false, 100));
}

void TestPreview::previewZoomUniformRender()
{
    PreviewPane pane;
    const QString md = QStringLiteral(
        "正文内容\n\n"
        "# 一级标题\n\n"
        "## 二级标题\n\n"
        "`行内代码`\n\n"
        "```\n代码块内容\n```\n\n"
        "| 单元 | 值 |\n| --- | --- |\n| 表格单元 | x |\n");
    pane.updateNow(md);

    QTextDocument *doc = pane.browser()->document();
    auto verifyPt = [](QTextDocument *document, const QString &needle, qreal expected) {
        const qreal size = pointSizeAt(document, needle);
        QVERIFY2(qAbs(size - expected) <= 1.0,
                 qPrintable(QStringLiteral("%1: 实际 %2pt，期望 %3pt")
                                .arg(needle)
                                .arg(size)
                                .arg(expected)));
    };
    verifyPt(doc, QStringLiteral("正文内容"), 11.0);
    verifyPt(doc, QStringLiteral("一级标题"), 20.0);
    verifyPt(doc, QStringLiteral("二级标题"), 17.0);
    verifyPt(doc, QStringLiteral("行内代码"), 11.0);
    verifyPt(doc, QStringLiteral("代码块内容"), 11.0);
    verifyPt(doc, QStringLiteral("表格单元"), 11.0);

    pane.setZoomPercent(200);
    QCOMPARE(pane.zoomPercent(), 200);
    doc = pane.browser()->document();
    verifyPt(doc, QStringLiteral("正文内容"), 22.0);
    verifyPt(doc, QStringLiteral("一级标题"), 40.0);
    verifyPt(doc, QStringLiteral("二级标题"), 34.0);
    verifyPt(doc, QStringLiteral("行内代码"), 22.0);
    verifyPt(doc, QStringLiteral("代码块内容"), 22.0);
    verifyPt(doc, QStringLiteral("表格单元"), 22.0);
}

void TestPreview::previewZoomHeadingUsesInlineStyle()
{
    // Qt 对 <h1>…<h6> 的布局字号由默认字体推导，CSS 字号不生效；
    // 修复方式是渲染前把标题改写成带内联 font-size 的 <p>。
    const QString body = Md4cBridge::toHtml(QStringLiteral("# 标题甲\n\n## 标题乙\n\n正文\n"));
    const QString html100 = Md4cBridge::wrapDocument(body, false, 100);
    QVERIFY2(html100.contains(QStringLiteral("font-size: 20pt")), qPrintable(html100.left(400)));
    QVERIFY(html100.contains(QStringLiteral("font-size: 17pt")));
    QVERIFY(html100.contains(QStringLiteral("font-weight: bold")));
    QVERIFY2(!html100.contains(QStringLiteral("<h1>")), qPrintable(html100.left(600)));

    const QString html200 = Md4cBridge::wrapDocument(body, false, 200);
    QVERIFY2(html200.contains(QStringLiteral("font-size: 40pt")), qPrintable(html200.left(400)));
    QVERIFY(html200.contains(QStringLiteral("font-size: 34pt")));
}

void TestPreview::previewZoomHeadingRenders()
{
    // 关键回归：只有标题的"实际渲染行高"随缩放变大，才能证明用户问题真修好。
    PreviewPane pane;
    pane.resize(900, 600);
    pane.show();
    QCoreApplication::processEvents();

    pane.updateNow(QStringLiteral("# 标题甲\n\n正文乙\n\n## 标题丙\n"));
    QCoreApplication::processEvents();
    QTextDocument *doc = pane.browser()->document();
    const qreal h1Before = lineHeightAt(doc, QStringLiteral("标题甲"));
    const qreal bodyBefore = lineHeightAt(doc, QStringLiteral("正文乙"));
    const qreal h2Before = lineHeightAt(doc, QStringLiteral("标题丙"));
    QVERIFY2(h1Before > 0 && bodyBefore > 0 && h2Before > 0,
             qPrintable(QStringLiteral("lineH: h1=%1 body=%2 h2=%3")
                            .arg(h1Before)
                            .arg(bodyBefore)
                            .arg(h2Before)));

    pane.setZoomPercent(200);
    QCoreApplication::processEvents();
    doc = pane.browser()->document();
    const qreal h1After = lineHeightAt(doc, QStringLiteral("标题甲"));
    const qreal bodyAfter = lineHeightAt(doc, QStringLiteral("正文乙"));
    const qreal h2After = lineHeightAt(doc, QStringLiteral("标题丙"));

    QVERIFY2(h1After > h1Before * 1.7,
             qPrintable(QStringLiteral("h1 lineH %1 -> %2").arg(h1Before).arg(h1After)));
    QVERIFY2(bodyAfter > bodyBefore * 1.5,
             qPrintable(QStringLiteral("body lineH %1 -> %2").arg(bodyBefore).arg(bodyAfter)));
    QVERIFY2(h2After > h2Before * 1.7,
             qPrintable(QStringLiteral("h2 lineH %1 -> %2").arg(h2Before).arg(h2After)));
}

void TestPreview::previewCtrlWheelZooms()
{
    PreviewPane pane;
    pane.updateNow(QStringLiteral("# 标题\n\n正文段落。"));

    QWidget *viewport = pane.browser()->viewport();
    sendWheel(viewport, 120, true);
    QCOMPARE(pane.zoomPercent(), 110);

    sendWheel(viewport, -240, true);
    QCOMPARE(pane.zoomPercent(), 90);

    // 无 Ctrl 的滚轮不缩放。
    sendWheel(viewport, 120, false);
    QCOMPARE(pane.zoomPercent(), 90);

    // 下限 / 上限 clamp。
    for (int i = 0; i < 20; ++i)
        sendWheel(viewport, -240, true);
    QCOMPARE(pane.zoomPercent(), 50);
    for (int i = 0; i < 40; ++i)
        sendWheel(viewport, 240, true);
    QCOMPARE(pane.zoomPercent(), 300);
}

void TestPreview::previewLargeDocumentPlaceholder()
{
    PreviewPane pane;
    const QString tooLarge(static_cast<int>(LargeFilePolicy::kMaxPreviewBytes) + 1,
                           QLatin1Char('a'));
    pane.updateNow(tooLarge);
    QVERIFY2(pane.browser()->toPlainText().contains(QStringLiteral("2 MB")),
             qPrintable(pane.browser()->toPlainText()));
}

void TestPreview::tabManagerPreviewVisibility()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString mdPath = dir.filePath(QStringLiteral("sample.md"));
    const QString txtPath = dir.filePath(QStringLiteral("plain.txt"));
    QVERIFY(writeBytes(mdPath, QStringLiteral("# 标题\n\n正文\n").toUtf8()));
    QVERIFY(writeBytes(txtPath, QStringLiteral("正文\n").toUtf8()));

    TabManager manager;
    manager.resize(1000, 600);
    manager.show();
    QCoreApplication::processEvents();

    auto load = [](const QString &path) {
        auto codec = std::make_unique<DocumentCodec>();
        QString error;
        if (!codec->loadFromFile(path, &error))
            return std::unique_ptr<DocumentCodec>();
        return codec;
    };

    const int firstIndex = manager.addDocument(load(mdPath), mdPath);
    QVERIFY(firstIndex >= 0);
    QVERIFY(!manager.isPreviewVisible(firstIndex));
    QVERIFY(manager.tabAt(firstIndex)->preview->isHidden());

    // 默认值改为显示后，新 md 标签自动显示预览。
    manager.setPreviewDefaultVisible(true);
    const int secondIndex = manager.addDocument(load(mdPath), mdPath);
    QVERIFY(manager.isPreviewVisible(secondIndex));

    // 非 md 文件不支持预览。
    const int txtIndex = manager.addDocument(load(txtPath), txtPath);
    QVERIFY(!manager.isPreviewVisible(txtIndex));

    // 缩放全局一致。
    manager.setPreviewZoomAll(150);
    QCOMPARE(manager.previewZoomPercent(), 150);
    QCOMPARE(manager.tabAt(firstIndex)->preview->zoomPercent(), 150);
    QCOMPARE(manager.tabAt(secondIndex)->preview->zoomPercent(), 150);
    QCOMPARE(manager.tabAt(txtIndex)->preview->zoomPercent(), 150);

    // 折叠后重新展开：分栏第二列恢复为可见宽度。
    manager.setPreviewVisible(firstIndex, false);
    QVERIFY(!manager.isPreviewVisible(firstIndex));
    manager.setPreviewVisible(firstIndex, true);
    QVERIFY(manager.isPreviewVisible(firstIndex));
    QCoreApplication::processEvents();
    const QList<int> sizes = manager.tabAt(firstIndex)->splitter->sizes();
    QCOMPARE(sizes.size(), 2);
    QVERIFY2(sizes.at(1) > 0, qPrintable(QStringLiteral("second column = %1").arg(sizes.at(1))));
}

void TestPreview::sampleFixtureFootnoteOrder()
{
    // 只读渲染用户样例，断言"脚注内容"在 aaa / hhhhhh 之前、删除线生效。
    const QString path = sampleFixturePath();
    QVERIFY2(QFile::exists(path), qPrintable(path));
    QFile file(path);
    QVERIFY(file.open(QIODevice::ReadOnly));
    const QString md = QString::fromUtf8(file.readAll());
    file.close();

    QVERIFY(md.contains(QStringLiteral("~~删除线~~")));
    const QString html = Md4cBridge::toHtml(md);
    QVERIFY(!html.contains(QStringLiteral("<del>")));
    QVERIFY(html.contains(QStringLiteral("<s>删除线</s>")));

    // 样例末尾标记为 ***aaa*** / hhhhhh；按不区分大小写定位，避免样例的
    // 大小写风格调整（如改成 ***AAA***）让这条顺序断言无谓地失效。
    const int notePos = html.indexOf(QStringLiteral("脚注内容"));
    const int aaaPos = html.indexOf(QStringLiteral("aaa"), 0, Qt::CaseInsensitive);
    const int hhhPos = html.indexOf(QStringLiteral("hhhhhh"), 0, Qt::CaseInsensitive);
    QVERIFY2(notePos >= 0, qPrintable(html));
    QVERIFY2(aaaPos > notePos, qPrintable(html));
    QVERIFY(hhhPos > aaaPos);
    QVERIFY(!html.contains(QStringLiteral("quillpadfnmark")));
}

void TestPreview::evidenceScreenshots()
{
    const QString figuresDir = qEnvironmentVariable("QUILLPAD_PREVIEW_EVIDENCE_DIR");
    if (figuresDir.isEmpty())
        QSKIP("未设置 QUILLPAD_PREVIEW_EVIDENCE_DIR，跳过证据截图");

    QVERIFY(QDir().mkpath(figuresDir));
    PreviewPane pane;
    pane.resize(920, 680);
    pane.show();
    QCoreApplication::processEvents();

    auto saveFigure = [&](const QString &name) {
        QCoreApplication::processEvents();
        const QString path = QDir(figuresDir).absoluteFilePath(name);
        QVERIFY2(pane.grab().save(path), qPrintable(path));
    };

    const QString strikeMd = QStringLiteral(
        "# 删除线 / 任务列表 / 表格验收\n\n"
        "普通 **粗体**、*斜体*、~~删除线~~ 与 `行内代码` 混排。\n\n"
        "- [x] 已完成的任务\n- [ ] 未完成的任务\n\n"
        "| 项目 | 状态 |\n| --- | --- |\n| ~~表格里的删除线~~ | 通过 |\n\n"
        "```cpp\n// ~~代码块里保持字面量~~\nreturn 0;\n```\n");
    pane.updateNow(strikeMd);
    saveFigure(QStringLiteral("01-strikethrough.png"));

    // 脚注原位：紧凑文档让整页可见，直接体现"脚注块在定义处、aaa/hhhhhh 在其后"。
    // （用户样例 tests/fixtures/sample.md 的顺序断言见 sampleFixtureFootnoteOrder，只读，不修改。）
    const QString footnoteMd = QStringLiteral(
        "# 脚注原位验收\n\n"
        "引用[^1] 之后的正文段落。\n\n"
        "[^1]: 这是脚注内容。\n\n"
        "***aaa***\n"
        "hhhhhh\n");
    pane.updateNow(footnoteMd);
    saveFigure(QStringLiteral("02-footnote-inplace.png"));

    const QString zoomMd = QStringLiteral(
        "# 缩放验收\n\n"
        "正文 11pt 基准，行内 `code`。\n\n"
        "## 二级标题\n\n"
        "> 引用块文字\n\n"
        "- 列表项文字\n\n"
        "| 列 | 值 |\n| --- | --- |\n| a | b |\n");
    pane.updateNow(zoomMd);
    pane.setZoomPercent(100);
    saveFigure(QStringLiteral("03-zoom100.png"));
    pane.setZoomPercent(200);
    saveFigure(QStringLiteral("03-zoom200.png"));

    pane.setZoomPercent(100);
    pane.setDarkTheme(true);
    pane.updateNow(strikeMd);
    saveFigure(QStringLiteral("04-dark-theme.png"));
}

QTEST_MAIN(TestPreview)
#include "tst_preview.moc"

#include <QtTest>

#include "editor/EditorWidget.h"

using namespace quillpad;

class TestUndo : public QObject
{
    Q_OBJECT

private slots:
    void manyUndoSteps();
    void multiCursorInsert();
    void readOnlyBlocksInput();
};

void TestUndo::manyUndoSteps()
{
    EditorWidget editor;
    for (int i = 0; i < 250; ++i) {
        // 每次插入单独成一步撤销（模拟 250 次独立的编辑命令）。
        QTextCursor cursor(editor.document());
        cursor.movePosition(QTextCursor::End);
        cursor.beginEditBlock();
        cursor.insertText(QStringLiteral("x"));
        cursor.endEditBlock();
    }

    QVERIFY2(editor.document()->availableUndoSteps() >= 200,
             qPrintable(QStringLiteral("可撤销步数：%1")
                            .arg(editor.document()->availableUndoSteps())));

    const int before = editor.document()->characterCount();
    for (int i = 0; i < 200; ++i)
        editor.undo();
    QVERIFY(editor.document()->characterCount() < before);

    for (int i = 0; i < 200; ++i)
        editor.redo();
    QCOMPARE(editor.document()->characterCount(), before);
}

void TestUndo::multiCursorInsert()
{
    EditorWidget editor;
    editor.setPlainText(QStringLiteral("abc\ndef"));

    QTextCursor cursor(editor.document());
    cursor.setPosition(1);
    editor.setTextCursor(cursor);
    editor.addExtraCursorBelow();
    QCOMPARE(editor.extraCursorCount(), 1);

    QTest::keyClick(&editor, Qt::Key_X);
    // 主光标与额外光标同时插入
    QCOMPARE(editor.toPlainText(), QStringLiteral("axbc\ndxef"));

    QTest::keyClick(&editor, Qt::Key_Escape);
    QCOMPARE(editor.extraCursorCount(), 0);
}

void TestUndo::readOnlyBlocksInput()
{
    EditorWidget editor;
    editor.setPlainText(QStringLiteral("read only"));
    editor.setReadOnlyWithReason(QStringLiteral("测试只读"));
    const QString before = editor.toPlainText();

    QTest::keyClicks(&editor, QStringLiteral("xyz"));
    QCOMPARE(editor.toPlainText(), before);
    QVERIFY(editor.isReadOnly());
}

QTEST_MAIN(TestUndo)
#include "tst_undo.moc"

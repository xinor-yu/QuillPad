#pragma once

// moc 需要在同一源文件里看到 Q_DECLARE_INTERFACE 才能解析 Q_INTERFACES。
#define QUILLPAD_PLUGIN_DECLARES_INTERFACE_IN_CPP
#include "plugin/IPlugin.h"

Q_DECLARE_INTERFACE(IPlugin, "com.quillpad.Editor.Plugin/1.0")

#include "plugin/PluginHost.h"

#include <QDateTime>
#include <QObject>
#include <QRegularExpression>
#include <QString>

class SampleToolsPlugin : public QObject, public IPlugin
{
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "com.quillpad.Editor.Plugin/1.0")
    Q_INTERFACES(IPlugin)

public:
    QString name() const override { return QStringLiteral("示例工具"); }
    QString version() const override { return QStringLiteral("1.0.0"); }

    bool initialize(quillpad::PluginHost *host) override
    {
        m_host = host;
        if (!m_host)
            return false;

        host->registerCommand(
            QStringLiteral("charStats"), QStringLiteral("字符统计"),
            [this]() { showCharacterStats(); }, QKeySequence(QStringLiteral("Alt+Shift+C")),
            QStringLiteral("统计当前文档字符数、行数、词数"));

        host->registerCommand(
            QStringLiteral("insertTimestamp"), QStringLiteral("插入时间戳"),
            [this]() {
                m_host->insertText(QDateTime::currentDateTime().toString(
                    QStringLiteral("yyyy-MM-dd HH:mm:ss")));
            },
            QKeySequence(QStringLiteral("Alt+Shift+T")),
            QStringLiteral("在光标处插入当前时间"));

        host->registerCommand(
            QStringLiteral("uppercaseSelection"), QStringLiteral("选区转大写"),
            [this]() {
                const QString selection = m_host->currentSelection();
                if (selection.isEmpty()) {
                    m_host->showMessage(QStringLiteral("请先选择要转换的文本。"));
                    return;
                }
                m_host->replaceSelection(selection.toUpper());
            },
            QKeySequence(),
            QStringLiteral("把选中文本转为大写"));
        return true;
    }

    void shutdown() override { m_host = nullptr; }

private:
    void showCharacterStats()
    {
        const QString text = m_host->currentDocumentText();
        const int characters = text.size();
        int lines = 0;
        if (!text.isEmpty())
            lines = text.count(QLatin1Char('\n')) + 1;
        const int words = text.split(QRegularExpression(QStringLiteral("\\s+")),
                                     Qt::SkipEmptyParts)
                              .size();
        m_host->showMessage(QStringLiteral("字符 %1，行 %2，词 %3")
                                .arg(characters)
                                .arg(lines)
                                .arg(words));
    }

    quillpad::PluginHost *m_host = nullptr;
};

#include "SampleToolsPlugin.moc"

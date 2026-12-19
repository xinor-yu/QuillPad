#include <QtTest>

#include "plugin/CommandRegistry.h"
#include "plugin/PluginHost.h"
#include "plugin/PluginManager.h"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>

using namespace quillpad;

class TestPlugin : public QObject
{
    Q_OBJECT

private slots:
    void loadsSamplePlugin();
    void badDllIsSkipped();
    void missingDirectoryIsSafe();
    void commandRunsThroughHost();
};

void TestPlugin::loadsSamplePlugin()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString pluginDir = dir.path() + QStringLiteral("/plugins");
    QVERIFY(QDir().mkpath(pluginDir));

    const QString source = QString::fromUtf8(QUILLPAD_SAMPLE_PLUGIN_PATH);
    QVERIFY2(QFile::exists(source), qPrintable(source));
    QVERIFY(QFile::copy(source, pluginDir + QStringLiteral("/sample_tools.dll")));

    CommandRegistry registry;
    PluginHost host;
    PluginManager manager(&registry, &host);

    QCOMPARE(manager.loadAll(pluginDir), 1);
    QVERIFY2(manager.failures().isEmpty(), qPrintable(manager.failures().join(QLatin1Char(';'))));
    QVERIFY(manager.loadedPlugins().size() == 1);

    const QVector<PluginCommand> commands = registry.commands();
    QVERIFY2(commands.size() >= 3, qPrintable(QString::number(commands.size())));
    for (const PluginCommand &command : commands) {
        QVERIFY(!command.id.isEmpty());
        QVERIFY(!command.title.isEmpty());
        QVERIFY(command.callback);
    }

    manager.unloadAll();
    QVERIFY(registry.isEmpty());
}

void TestPlugin::badDllIsSkipped()
{
    QTemporaryDir dir;
    const QString pluginDir = dir.path() + QStringLiteral("/plugins");
    QVERIFY(QDir().mkpath(pluginDir));

    QFile bad(pluginDir + QStringLiteral("/broken.dll"));
    QVERIFY(bad.open(QIODevice::WriteOnly));
    bad.write("this is not a valid plugin");
    bad.close();

    QFile good(pluginDir + QStringLiteral("/sample_tools.dll"));
    QVERIFY(good.open(QIODevice::WriteOnly));
    const QByteArray pluginBytes = [&]() {
        QFile source(QString::fromUtf8(QUILLPAD_SAMPLE_PLUGIN_PATH));
        return source.open(QIODevice::ReadOnly) ? source.readAll() : QByteArray();
    }();
    good.write(pluginBytes);
    good.close();

    CommandRegistry registry;
    PluginHost host;
    PluginManager manager(&registry, &host);

    const int loaded = manager.loadAll(pluginDir);
    QCOMPARE(loaded, 1);
    QCOMPARE(manager.failures().size(), 1);
    manager.unloadAll();
}

void TestPlugin::missingDirectoryIsSafe()
{
    CommandRegistry registry;
    PluginHost host;
    PluginManager manager(&registry, &host);
    QCOMPARE(manager.loadAll(QStringLiteral("Z:/definitely/no/plugins")), 0);
    QVERIFY(registry.isEmpty());
}

void TestPlugin::commandRunsThroughHost()
{
    QTemporaryDir dir;
    const QString pluginDir = dir.path() + QStringLiteral("/plugins");
    QVERIFY(QDir().mkpath(pluginDir));
    QVERIFY(QFile::copy(QString::fromUtf8(QUILLPAD_SAMPLE_PLUGIN_PATH),
                        pluginDir + QStringLiteral("/sample_tools.dll")));

    CommandRegistry registry;
    PluginHost host;
    host.setTextProvider([]() { return QStringLiteral("第一行\n第二行 with words"); });
    host.setSelectedProvider([]() { return QStringLiteral("abc"); });
    QString message;
    host.setMessager([&message](const QString &text) { message = text; });
    host.setReplaceSelection([](const QString &) { return true; });

    PluginManager manager(&registry, &host);
    QCOMPARE(manager.loadAll(pluginDir), 1);

    const PluginCommand *stats = registry.find(QStringLiteral("示例工具.charStats"));
    QVERIFY(stats != nullptr);
    QVERIFY(stats->callback);
    stats->callback();
    QVERIFY2(message.contains(QStringLiteral("字符")), qPrintable(message));

    manager.unloadAll();
}

QTEST_GUILESS_MAIN(TestPlugin)
#include "tst_plugin.moc"

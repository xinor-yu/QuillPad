#pragma once

#include "CommandRegistry.h"
#include "IPlugin.h"

#include <QObject>
#include <QStringList>

class QPluginLoader;

namespace quillpad {

class PluginHost;

// 扫描 <exe目录>/plugins/*.dll，逐个隔离加载：instance() 为空、IID 不匹配、
// initialize 失败/抛异常 → 只记日志并跳过，主程序照常启动。
class PluginManager : public QObject
{
    Q_OBJECT

public:
    PluginManager(CommandRegistry *registry, PluginHost *host, QObject *parent = nullptr);
    ~PluginManager() override;

    int loadAll(const QString &directory);
    void unloadAll();

    QStringList loadedPlugins() const { return m_loadedNames; }
    QStringList failures() const { return m_failures; }
    QString pluginDirectory() const { return m_directory; }

signals:
    void pluginsChanged();

private:
    struct LoadedPlugin {
        QPluginLoader *loader = nullptr;
        IPlugin *plugin = nullptr;
        QString file;
        QString name;
    };

    CommandRegistry *m_registry;
    PluginHost *m_host;
    QVector<LoadedPlugin> m_loaded;
    QStringList m_loadedNames;
    QStringList m_failures;
    QString m_directory;
};

} // namespace quillpad

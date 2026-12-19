#include "PluginManager.h"

#include "IPlugin.h"
#include "PluginHost.h"

#include "../util/PathUtils.h"

#include <QDir>
#include <QDebug>
#include <QFileInfo>
#include <QPluginLoader>

namespace quillpad {

PluginManager::PluginManager(CommandRegistry *registry, PluginHost *host, QObject *parent)
    : QObject(parent), m_registry(registry), m_host(host)
{
    Q_ASSERT(m_registry && m_host);
}

PluginManager::~PluginManager()
{
    unloadAll();
}

int PluginManager::loadAll(const QString &directory)
{
    unloadAll();
    m_directory = directory;

    QDir dir(directory);
    if (!dir.exists()) {
        qInfo() << "插件目录不存在，跳过加载：" << directory;
        return 0;
    }

    const QStringList files = dir.entryList(QStringList() << QStringLiteral("*.dll"),
                                           QDir::Files | QDir::Readable, QDir::Name);
    int loadedCount = 0;
    for (const QString &fileName : files) {
        const QString filePath = dir.absoluteFilePath(fileName);

        auto *loader = new QPluginLoader(filePath, this);
        if (!loader->load()) {
            const QString error = loader->errorString();
            qWarning() << "插件加载失败（已跳过）：" << filePath << error;
            m_failures.append(QStringLiteral("%1：%2").arg(fileName, error));
            loader->deleteLater();
            continue;
        }

        QObject *instance = loader->instance();
        if (!instance) {
            qWarning() << "插件 instance() 为空（已跳过）：" << filePath << loader->errorString();
            m_failures.append(QStringLiteral("%1：instance() 为空").arg(fileName));
            loader->unload();
            loader->deleteLater();
            continue;
        }

        auto *plugin = qobject_cast<IPlugin *>(instance);
        if (!plugin) {
            qWarning() << "插件 IID 不匹配（已跳过）：" << filePath;
            m_failures.append(QStringLiteral("%1：IID 不匹配").arg(fileName));
            loader->unload();
            loader->deleteLater();
            continue;
        }

        const QString pluginName = plugin->name().isEmpty() ? fileName : plugin->name();
        m_host->setContext(m_registry, pluginName);

        bool initialized = false;
        try {
            initialized = plugin->initialize(m_host);
        } catch (const std::exception &ex) {
            qCritical() << "插件 initialize 抛出异常：" << pluginName << ex.what();
        } catch (...) {
            qCritical() << "插件 initialize 抛出未知异常：" << pluginName;
        }

        if (!initialized) {
            qWarning() << "插件初始化失败（已跳过）：" << pluginName;
            m_failures.append(QStringLiteral("%1：初始化失败").arg(fileName));
            m_registry->removePluginCommands(pluginName);
            loader->unload();
            loader->deleteLater();
            continue;
        }

        LoadedPlugin record;
        record.loader = loader;
        record.plugin = plugin;
        record.file = filePath;
        record.name = pluginName;
        m_loaded.append(record);
        m_loadedNames.append(QStringLiteral("%1 %2").arg(pluginName, plugin->version()));
        qInfo() << "插件已加载：" << pluginName << plugin->version() << filePath;
        ++loadedCount;
    }

    m_host->setContext(m_registry, QString());
    if (loadedCount > 0)
        emit pluginsChanged();
    return loadedCount;
}

void PluginManager::unloadAll()
{
    for (int i = m_loaded.size() - 1; i >= 0; --i) {
        LoadedPlugin &record = m_loaded[i];
        if (record.plugin) {
            try {
                record.plugin->shutdown();
            } catch (...) {
                qWarning() << "插件 shutdown 抛出异常：" << record.name;
            }
        }
        m_registry->removePluginCommands(record.name);
        if (record.loader) {
            record.loader->unload();
            record.loader->deleteLater();
        }
    }
    const bool had = !m_loaded.isEmpty();
    m_loaded.clear();
    m_loadedNames.clear();
    if (had)
        emit pluginsChanged();
}

} // namespace quillpad

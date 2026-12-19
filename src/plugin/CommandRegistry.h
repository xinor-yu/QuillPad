#pragma once

#include <QHash>
#include <QKeySequence>
#include <QString>
#include <QVector>

#include <functional>

namespace quillpad {

struct PluginCommand {
    QString id;             // 全局唯一（<plugin>.<local>）
    QString title;          // 菜单显示文本
    QString description;
    QKeySequence shortcut;
    QString pluginName;
    std::function<void()> callback;
};

// 命令注册表：插件只登记命令，主菜单据此自动生成「插件」子菜单。
// 全部 inline / header-only，避免插件 DLL 依赖主程序的导出符号。
class CommandRegistry
{
public:
    bool registerCommand(const PluginCommand &command)
    {
        if (command.id.isEmpty() || !command.callback)
            return false;
        for (const PluginCommand &existing : m_commands) {
            if (existing.id == command.id)
                return false;
        }
        m_commands.append(command);
        return true;
    }

    QVector<PluginCommand> commands() const { return m_commands; }

    QVector<PluginCommand> commandsForPlugin(const QString &pluginName) const
    {
        QVector<PluginCommand> result;
        for (const PluginCommand &c : m_commands) {
            if (c.pluginName == pluginName)
                result.append(c);
        }
        return result;
    }

    const PluginCommand *find(const QString &id) const
    {
        for (const PluginCommand &c : m_commands) {
            if (c.id == id)
                return &c;
        }
        return nullptr;
    }

    void removePluginCommands(const QString &pluginName)
    {
        for (int i = m_commands.size() - 1; i >= 0; --i) {
            if (m_commands.at(i).pluginName == pluginName)
                m_commands.removeAt(i);
        }
    }

    void clear() { m_commands.clear(); }
    bool isEmpty() const { return m_commands.isEmpty(); }

private:
    QVector<PluginCommand> m_commands;
};

} // namespace quillpad

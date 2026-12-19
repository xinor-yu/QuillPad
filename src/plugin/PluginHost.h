#pragma once

#include "CommandRegistry.h"

#include <QString>
#include <QVariant>

#include <functional>

namespace quillpad {

// 暴露给插件的受限能力门面：只有"读文本/改选区/插入/提示/读写配置"，
// 不暴露 QWidget*，避免 ABI 泄漏。全部 inline，插件无需链接主程序符号。
class PluginHost
{
public:
    using TextProvider = std::function<QString()>;
    using SelectedProvider = std::function<QString()>;
    using TextMutator = std::function<bool(const QString &)>;
    using Messager = std::function<void(const QString &)>;
    using ConfigGetter = std::function<QVariant(const QString &, const QString &, const QVariant &)>;
    using ConfigSetter = std::function<void(const QString &, const QString &, const QVariant &)>;

    void setTextProvider(TextProvider fn) { m_currentText = std::move(fn); }
    void setSelectedProvider(SelectedProvider fn) { m_selectedText = std::move(fn); }
    void setReplaceSelection(TextMutator fn) { m_replaceSelection = std::move(fn); }
    void setInsertText(TextMutator fn) { m_insertText = std::move(fn); }
    void setMessager(Messager fn) { m_message = std::move(fn); }
    void setConfigGetter(ConfigGetter fn) { m_configGet = std::move(fn); }
    void setConfigSetter(ConfigSetter fn) { m_configSet = std::move(fn); }

    // 由 PluginManager 在加载每个插件前设置。
    void setContext(CommandRegistry *registry, const QString &pluginName)
    {
        m_registry = registry;
        m_pluginName = pluginName;
    }

    QString currentDocumentText() const { return m_currentText ? m_currentText() : QString(); }
    QString currentSelection() const { return m_selectedText ? m_selectedText() : QString(); }

    bool replaceSelection(const QString &text) const
    {
        return m_replaceSelection ? m_replaceSelection(text) : false;
    }
    bool insertText(const QString &text) const
    {
        return m_insertText ? m_insertText(text) : false;
    }
    void showMessage(const QString &message) const
    {
        if (m_message)
            m_message(message);
    }

    bool registerCommand(const QString &localId, const QString &title,
                         const std::function<void()> &callback,
                         const QKeySequence &shortcut = QKeySequence(),
                         const QString &description = QString())
    {
        if (!m_registry || m_pluginName.isEmpty() || !callback)
            return false;
        PluginCommand command;
        command.id = m_pluginName + QLatin1Char('.') + localId;
        command.title = title;
        command.description = description;
        command.shortcut = shortcut;
        command.pluginName = m_pluginName;
        command.callback = callback;
        return m_registry->registerCommand(command);
    }

    QVariant configValue(const QString &key, const QVariant &defaultValue = QVariant()) const
    {
        return m_configGet ? m_configGet(m_pluginName, key, defaultValue) : defaultValue;
    }
    void setConfigValue(const QString &key, const QVariant &value) const
    {
        if (m_configSet)
            m_configSet(m_pluginName, key, value);
    }

    QString pluginName() const { return m_pluginName; }
    CommandRegistry *registry() const { return m_registry; }

private:
    CommandRegistry *m_registry = nullptr;
    QString m_pluginName;

    TextProvider m_currentText;
    SelectedProvider m_selectedText;
    TextMutator m_replaceSelection;
    TextMutator m_insertText;
    Messager m_message;
    ConfigGetter m_configGet;
    ConfigSetter m_configSet;
};

} // namespace quillpad

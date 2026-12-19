#include "Actions.h"

#include <QAction>

namespace quillpad {

ActionRegistry::ActionRegistry(QObject *parent)
    : QObject(parent)
{
}

QAction *ActionRegistry::add(const QString &id, const QString &text,
                             const QKeySequence &shortcut, const QString &statusTip,
                             bool checkable)
{
    if (m_actions.contains(id))
        return m_actions.value(id);

    auto *action = new QAction(text, this);
    if (!shortcut.isEmpty())
        action->setShortcut(shortcut);
    action->setShortcutContext(Qt::WindowShortcut);
    if (!statusTip.isEmpty())
        action->setStatusTip(statusTip);
    action->setCheckable(checkable);
    action->setObjectName(id);
    m_actions.insert(id, action);
    return action;
}

QAction *ActionRegistry::get(const QString &id) const
{
    return m_actions.value(id, nullptr);
}

bool ActionRegistry::contains(const QString &id) const
{
    return m_actions.contains(id);
}

QList<QAction *> ActionRegistry::all() const
{
    return m_actions.values();
}

} // namespace quillpad

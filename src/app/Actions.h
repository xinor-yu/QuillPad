#pragma once

#include <QHash>
#include <QKeySequence>
#include <QObject>
#include <QString>

class QAction;

namespace quillpad {

// 菜单/快捷键统一注册：MainWindow 只按 id 取动作，避免散落的 new QAction。
class ActionRegistry : public QObject
{
    Q_OBJECT

public:
    explicit ActionRegistry(QObject *parent = nullptr);

    QAction *add(const QString &id, const QString &text,
                 const QKeySequence &shortcut = QKeySequence(),
                 const QString &statusTip = QString(), bool checkable = false);
    QAction *get(const QString &id) const;
    bool contains(const QString &id) const;
    QList<QAction *> all() const;

private:
    QHash<QString, QAction *> m_actions;
};

} // namespace quillpad

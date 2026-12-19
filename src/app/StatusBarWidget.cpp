#include "StatusBarWidget.h"

#include <QHBoxLayout>
#include <QLabel>

namespace quillpad {

namespace {
QLabel *makeLabel(QWidget *parent, const QString &objectName = QString())
{
    auto *label = new QLabel(parent);
    if (!objectName.isEmpty())
        label->setObjectName(objectName);
    label->setContentsMargins(4, 0, 4, 0);
    return label;
}
QLabel *makeSeparator(QWidget *parent)
{
    auto *label = new QLabel(QStringLiteral("│"), parent);
    label->setStyleSheet(QStringLiteral("color: rgba(128,128,128,0.6);"));
    return label;
}
} // namespace

StatusBarWidget::StatusBarWidget(QWidget *parent)
    : QWidget(parent)
{
    m_positionLabel = makeLabel(this, QStringLiteral("positionLabel"));
    m_positionLabel->setMinimumWidth(110);
    m_encodingLabel = makeLabel(this, QStringLiteral("encodingLabel"));
    m_encodingLabel->setMinimumWidth(90);
    m_eolLabel = makeLabel(this, QStringLiteral("eolLabel"));
    m_eolLabel->setMinimumWidth(60);
    m_readOnlyLabel = makeLabel(this, QStringLiteral("readOnlyIndicator"));
    m_readOnlyLabel->hide();
    m_syntaxLabel = makeLabel(this, QStringLiteral("syntaxLabel"));
    m_syntaxLabel->setMinimumWidth(70);
    m_extraCursorLabel = makeLabel(this, QStringLiteral("extraCursorLabel"));
    m_extraCursorLabel->hide();
    m_statsLabel = makeLabel(this, QStringLiteral("statsLabel"));
    m_statsLabel->setMinimumWidth(170);

    auto *layout = new QHBoxLayout(this);
    layout->setContentsMargins(6, 0, 6, 0);
    layout->setSpacing(2);
    layout->addWidget(m_positionLabel);
    layout->addWidget(makeSeparator(this));
    layout->addWidget(m_encodingLabel);
    layout->addWidget(makeSeparator(this));
    layout->addWidget(m_eolLabel);
    layout->addWidget(makeSeparator(this));
    layout->addWidget(m_syntaxLabel);
    layout->addWidget(makeSeparator(this));
    layout->addWidget(m_readOnlyLabel);
    layout->addWidget(m_extraCursorLabel);
    layout->addStretch(1);
    layout->addWidget(m_statsLabel);
}

void StatusBarWidget::setPosition(int line, int column)
{
    m_positionLabel->setText(QStringLiteral("行 %1，列 %2").arg(line).arg(column));
}

void StatusBarWidget::setEncoding(const QString &text)
{
    m_encodingLabel->setText(QStringLiteral("编码：%1").arg(text));
}

void StatusBarWidget::setEol(const QString &text, bool mixed)
{
    m_eolLabel->setText(QStringLiteral("换行：%1").arg(text));
    m_eolLabel->setStyleSheet(mixed ? QStringLiteral("font-weight: bold;") : QString());
}

void StatusBarWidget::setReadOnly(bool readOnly, const QString &reason)
{
    m_readOnlyLabel->setVisible(readOnly);
    m_readOnlyLabel->setText(QStringLiteral("只读"));
    m_readOnlyLabel->setToolTip(reason);
}

void StatusBarWidget::setStats(int characterCount, int selectedCount)
{
    if (selectedCount > 0)
        m_statsLabel->setText(QStringLiteral("字符 %1 | 选中 %2").arg(characterCount).arg(selectedCount));
    else
        m_statsLabel->setText(QStringLiteral("字符 %1").arg(characterCount));
}

void StatusBarWidget::setExtraCursors(int count)
{
    m_extraCursorLabel->setVisible(count > 0);
    if (count > 0)
        m_extraCursorLabel->setText(QStringLiteral("额外光标 %1").arg(count));
}

void StatusBarWidget::setSyntax(const QString &text)
{
    m_syntaxLabel->setText(QStringLiteral("语法：%1").arg(text));
}

} // namespace quillpad

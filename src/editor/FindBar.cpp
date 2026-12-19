#include "FindBar.h"

#include <QCheckBox>
#include <QEvent>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QToolButton>
#include <QVBoxLayout>

namespace quillpad {

FindBar::FindBar(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("findBar"));

    m_searchEdit = new QLineEdit(this);
    m_searchEdit->setObjectName(QStringLiteral("findSearchEdit"));
    m_searchEdit->setPlaceholderText(QStringLiteral("查找内容"));
    m_searchEdit->setClearButtonEnabled(true);
    m_searchEdit->setMinimumWidth(200);

    m_previousButton = new QToolButton(this);
    m_previousButton->setText(QStringLiteral("↑"));
    m_previousButton->setToolTip(QStringLiteral("上一个（Shift+Enter）"));
    m_nextButton = new QToolButton(this);
    m_nextButton->setText(QStringLiteral("↓"));
    m_nextButton->setToolTip(QStringLiteral("下一个（Enter）"));

    m_statusLabel = new QLabel(this);
    m_statusLabel->setObjectName(QStringLiteral("findStatus"));
    m_statusLabel->setMinimumWidth(140);
    m_statusLabel->setText(QStringLiteral("输入后自动查找"));

    m_closeButton = new QToolButton(this);
    m_closeButton->setText(QStringLiteral("✕"));
    m_closeButton->setToolTip(QStringLiteral("关闭查找条（Esc）"));

    m_replaceEdit = new QLineEdit(this);
    m_replaceEdit->setPlaceholderText(QStringLiteral("替换为"));
    m_replaceEdit->setClearButtonEnabled(true);
    m_replaceEdit->setMinimumWidth(200);

    m_caseCheck = new QCheckBox(QStringLiteral("区分大小写"), this);
    m_wholeWordCheck = new QCheckBox(QStringLiteral("整词"), this);
    m_regexCheck = new QCheckBox(QStringLiteral("正则"), this);

    auto *replaceButton = new QToolButton(this);
    replaceButton->setText(QStringLiteral("替换"));
    auto *replaceAllButton = new QToolButton(this);
    replaceAllButton->setText(QStringLiteral("全部替换"));

    auto *topRow = new QHBoxLayout;
    topRow->setContentsMargins(0, 0, 0, 0);
    topRow->setSpacing(6);
    topRow->addWidget(new QLabel(QStringLiteral("查找"), this));
    topRow->addWidget(m_searchEdit, 1);
    topRow->addWidget(m_previousButton);
    topRow->addWidget(m_nextButton);
    topRow->addWidget(m_statusLabel);
    topRow->addWidget(m_closeButton);

    auto *bottomRow = new QHBoxLayout;
    bottomRow->setContentsMargins(0, 0, 0, 0);
    bottomRow->setSpacing(6);
    bottomRow->addWidget(new QLabel(QStringLiteral("替换"), this));
    bottomRow->addWidget(m_replaceEdit, 1);
    bottomRow->addWidget(m_caseCheck);
    bottomRow->addWidget(m_wholeWordCheck);
    bottomRow->addWidget(m_regexCheck);
    bottomRow->addWidget(replaceButton);
    bottomRow->addWidget(replaceAllButton);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(8, 6, 8, 6);
    layout->setSpacing(6);
    layout->addLayout(topRow);
    layout->addLayout(bottomRow);

    connect(m_searchEdit, &QLineEdit::textChanged, this, [this]() { emit criteriaChanged(); });
    connect(m_caseCheck, &QCheckBox::toggled, this, [this]() { emit criteriaChanged(); });
    connect(m_wholeWordCheck, &QCheckBox::toggled, this, [this]() { emit criteriaChanged(); });
    connect(m_regexCheck, &QCheckBox::toggled, this, [this]() { emit criteriaChanged(); });
    connect(m_nextButton, &QToolButton::clicked, this, [this]() { emit findNext(); });
    connect(m_previousButton, &QToolButton::clicked, this, [this]() { emit findPrevious(); });
    connect(replaceButton, &QToolButton::clicked, this, [this]() { emit replaceOne(); });
    connect(replaceAllButton, &QToolButton::clicked, this, [this]() { emit replaceAll(); });
    connect(m_closeButton, &QToolButton::clicked, this, [this]() { emit closeRequested(); });

    m_searchEdit->installEventFilter(this);
    m_replaceEdit->installEventFilter(this);
}

SearchOptions FindBar::options() const
{
    SearchOptions options;
    options.query = m_searchEdit->text();
    options.caseSensitive = m_caseCheck->isChecked();
    options.wholeWord = m_wholeWordCheck->isChecked();
    options.regex = m_regexCheck->isChecked();
    return options;
}

QString FindBar::replacement() const
{
    return m_replaceEdit->text();
}

QString FindBar::searchText() const
{
    return m_searchEdit->text();
}

void FindBar::setStatusText(const QString &text)
{
    m_statusLabel->setText(text);
}

void FindBar::setSearchText(const QString &text)
{
    m_searchEdit->setText(text);
    m_searchEdit->selectAll();
}

void FindBar::focusSearch()
{
    m_searchEdit->setFocus(Qt::ShortcutFocusReason);
    m_searchEdit->selectAll();
}

void FindBar::focusReplace()
{
    m_replaceEdit->setFocus(Qt::ShortcutFocusReason);
    m_replaceEdit->selectAll();
}

bool FindBar::searchHasFocus() const
{
    return m_searchEdit->hasFocus() || m_replaceEdit->hasFocus();
}

bool FindBar::eventFilter(QObject *watched, QEvent *event)
{
    if (event->type() == QEvent::KeyPress) {
        auto *keyEvent = static_cast<QKeyEvent *>(event);
        if (keyEvent->key() == Qt::Key_Escape) {
            emit closeRequested();
            return true;
        }
        if (watched == m_searchEdit && (keyEvent->key() == Qt::Key_Return
                                        || keyEvent->key() == Qt::Key_Enter)) {
            if (keyEvent->modifiers() & Qt::ShiftModifier)
                emit findPrevious();
            else
                emit findNext();
            return true;
        }
    }
    return QWidget::eventFilter(watched, event);
}

} // namespace quillpad

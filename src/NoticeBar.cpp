#include "NoticeBar.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QStyle>
#include <QToolButton>

NoticeBar::NoticeBar(QWidget *parent) : QFrame(parent)
{
    setObjectName(QStringLiteral("noticeBar"));
    auto *h = new QHBoxLayout(this);
    h->setContentsMargins(14, 6, 8, 6);
    h->setSpacing(8);
    m_text = new QLabel;
    m_text->setTextFormat(Qt::PlainText);
    h->addWidget(m_text, 1);
    m_actions = new QHBoxLayout;
    m_actions->setSpacing(6);
    h->addLayout(m_actions);
    auto *close = new QToolButton;
    close->setObjectName(QStringLiteral("noticeClose"));
    close->setText(QStringLiteral("×"));
    close->setToolTip(tr("Dismiss"));
    close->setCursor(Qt::PointingHandCursor);
    h->addWidget(close);
    connect(close, &QToolButton::clicked, this, &NoticeBar::dismiss);

    m_timer.setSingleShot(true);
    connect(&m_timer, &QTimer::timeout, this, &NoticeBar::dismiss);
    hide();
}

void NoticeBar::showMessage(const QString &text, const QList<Action> &actions, int timeoutMs, bool danger)
{
    while (QLayoutItem *item = m_actions->takeAt(0)) {
        if (QWidget *w = item->widget()) {
            w->hide(); // deleted later, but must not linger on screen meanwhile
            w->deleteLater();
        }
        delete item;
    }
    m_text->setText(text);
    for (const Action &a : actions) {
        auto *b = new QPushButton(a.first);
        b->setObjectName(QStringLiteral("noticeAction"));
        b->setCursor(Qt::PointingHandCursor);
        const auto fn = a.second;
        connect(b, &QPushButton::clicked, this, [this, fn] {
            dismiss(); // first: the action may show a new notice
            if (fn)
                fn();
        });
        m_actions->addWidget(b);
    }
    setProperty("danger", danger);
    style()->unpolish(this);
    style()->polish(this);
    show();
    if (timeoutMs > 0)
        m_timer.start(timeoutMs);
    else
        m_timer.stop();
}

void NoticeBar::dismiss()
{
    m_timer.stop();
    hide();
}

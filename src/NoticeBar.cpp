#include "NoticeBar.h"

#include <QCompleter>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLineEdit>
#include <QStringListModel>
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
    h->addWidget(m_text);
    m_input = new QLineEdit;
    m_input->setObjectName(QStringLiteral("noticeInput"));
    m_input->hide();
    m_input->installEventFilter(this);
    m_completions = new QStringListModel(this);
    auto *completer = new QCompleter(m_completions, this);
    completer->setCaseSensitivity(Qt::CaseInsensitive);
    completer->setFilterMode(Qt::MatchContains);
    m_input->setCompleter(completer);
    h->addWidget(m_input, 1);
    h->addStretch(); // only takes space when there's no input
    connect(m_input, &QLineEdit::returnPressed, this, [this] {
        const QString text = m_input->text();
        auto fn = m_onSubmit;
        dismiss();
        if (fn)
            fn(text);
    });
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
    m_input->hide();
    m_onSubmit = nullptr;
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
    const bool wasVisible = isVisible();
    m_onSubmit = nullptr;
    if (m_input->hasFocus())
        m_input->clearFocus();
    hide();
    if (wasVisible)
        emit closed();
}

void NoticeBar::showPrompt(const QString &label, const QString &placeholder, const QStringList &completions,
                           std::function<void(const QString &)> onSubmit)
{
    showMessage(label, {}, 0, false);
    m_onSubmit = std::move(onSubmit);
    m_completions->setStringList(completions);
    m_input->clear();
    m_input->setPlaceholderText(placeholder);
    m_input->show();
    m_input->setFocus(Qt::ShortcutFocusReason);
}

bool NoticeBar::eventFilter(QObject *obj, QEvent *e)
{
    if (obj == m_input && (e->type() == QEvent::ShortcutOverride || e->type() == QEvent::KeyPress)
        && static_cast<QKeyEvent *>(e)->key() == Qt::Key_Escape) {
        e->accept();
        if (e->type() == QEvent::KeyPress) // claim Esc from the window's shortcut, then cancel
            dismiss();
        return true;
    }
    return QFrame::eventFilter(obj, e);
}

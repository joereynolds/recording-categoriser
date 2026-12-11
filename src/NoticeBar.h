#pragma once

#include <QFrame>
#include <QList>
#include <QPair>
#include <QTimer>
#include <functional>

class QHBoxLayout;
class QLabel;

// A slim, non-modal message bar docked above the list (used instead of popup
// dialogs, which disrupt tiling window managers).
class NoticeBar : public QFrame {
    Q_OBJECT
public:
    using Action = QPair<QString, std::function<void()>>;
    explicit NoticeBar(QWidget *parent = nullptr);

    // timeoutMs 0 = stays until dismissed or an action is clicked.
    void showMessage(const QString &text, const QList<Action> &actions, int timeoutMs = 0, bool danger = false);
    void dismiss();

private:
    QLabel *m_text;
    QHBoxLayout *m_actions;
    QTimer m_timer;
};

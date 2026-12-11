#pragma once

#include <QFrame>
#include <QList>
#include <QPair>
#include <QTimer>
#include <functional>

class QHBoxLayout;
class QLabel;
class QLineEdit;
class QStringListModel;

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
    // An inline text prompt (instead of an input dialog). Enter submits, Esc cancels.
    void showPrompt(const QString &label, const QString &placeholder, const QStringList &completions,
                    std::function<void(const QString &)> onSubmit);

signals:
    void closed(); // dismissed, cancelled or submitted

protected:
    bool eventFilter(QObject *obj, QEvent *e) override;

private:
    QLabel *m_text;
    QHBoxLayout *m_actions;
    QTimer m_timer;
    QLineEdit *m_input;
    QStringListModel *m_completions;
    std::function<void(const QString &)> m_onSubmit;
};

#pragma once

#include <QList>
#include <QObject>
#include <QPair>
#include <QTimer>

class QMediaPlayer;

// Works out recording lengths in the background, one file at a time.
class DurationProber : public QObject {
    Q_OBJECT
public:
    using Item = QPair<QString, QString>; // fingerprint, path
    explicit DurationProber(QObject *parent = nullptr);

    void enqueue(const QList<Item> &items);
    void clear();
    int pending() const { return int(m_queue.size()); }

signals:
    void durationFound(const QString &fingerprint, qint64 ms); // 0 = couldn't tell

private:
    void next();
    void finish(qint64 ms);

    QMediaPlayer *m_player;
    QTimer m_timeout;
    QList<Item> m_queue;
    QString m_current;
};

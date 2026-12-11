#include "DurationProber.h"

#include <QMediaPlayer>
#include <QUrl>

DurationProber::DurationProber(QObject *parent) : QObject(parent)
{
    m_player = new QMediaPlayer(this);
    m_timeout.setSingleShot(true);
    m_timeout.setInterval(8000);

    connect(m_player, &QMediaPlayer::durationChanged, this, [this](qint64 d) {
        if (d > 0)
            finish(d);
    });
    connect(m_player, &QMediaPlayer::mediaStatusChanged, this, [this](QMediaPlayer::MediaStatus s) {
        if (s == QMediaPlayer::InvalidMedia)
            finish(0);
        else if ((s == QMediaPlayer::LoadedMedia || s == QMediaPlayer::BufferedMedia) && m_player->duration() > 0)
            finish(m_player->duration());
    });
    connect(m_player, &QMediaPlayer::errorOccurred, this, [this] { finish(0); });
    connect(&m_timeout, &QTimer::timeout, this, [this] { finish(0); });
}

void DurationProber::enqueue(const QList<Item> &items)
{
    m_queue.append(items);
    if (m_current.isEmpty())
        QMetaObject::invokeMethod(this, &DurationProber::next, Qt::QueuedConnection);
}

void DurationProber::clear() { m_queue.clear(); }

void DurationProber::next()
{
    if (!m_current.isEmpty())
        return;
    if (m_queue.isEmpty()) {
        m_player->setSource(QUrl());
        return;
    }
    const Item item = m_queue.takeFirst();
    m_current = item.first;
    m_timeout.start();
    m_player->setSource(QUrl::fromLocalFile(item.second));
}

void DurationProber::finish(qint64 ms)
{
    if (m_current.isEmpty())
        return;
    const QString fp = m_current;
    m_current.clear();
    m_timeout.stop();
    emit durationFound(fp, qMax<qint64>(0, ms));
    QMetaObject::invokeMethod(this, &DurationProber::next, Qt::QueuedConnection);
}

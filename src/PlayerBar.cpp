#include "PlayerBar.h"

#include "Icons.h"
#include "Recording.h"
#include "Waveform.h"

#include <QAudioOutput>
#include <QCheckBox>
#include <QEvent>
#include <QHBoxLayout>
#include <QLabel>
#include <QSlider>
#include <QToolButton>
#include <QUrl>
#include <QVBoxLayout>

PlayerBar::PlayerBar(QWidget *parent) : QWidget(parent)
{
    setObjectName(QStringLiteral("playerBar"));
    setAttribute(Qt::WA_StyledBackground);

    m_player = new QMediaPlayer(this);
    m_output = new QAudioOutput(this);
    m_player->setAudioOutput(m_output);

    m_playBtn = new QToolButton;
    m_playBtn->setObjectName(QStringLiteral("playButton"));
    m_playBtn->setIconSize(QSize(20, 20));
    m_playBtn->setToolTip(tr("Play / pause (Space)"));
    m_playBtn->setCursor(Qt::PointingHandCursor);

    auto transport = [](const QString &tip) {
        auto *b = new QToolButton;
        b->setObjectName(QStringLiteral("transport"));
        b->setToolTip(tip);
        b->setIconSize(QSize(18, 18));
        b->setCursor(Qt::PointingHandCursor);
        return b;
    };
    m_backBtn = transport(tr("Back 5 s (Left)"));
    m_stopBtn = transport(tr("Stop"));
    m_fwdBtn = transport(tr("Forward 5 s (Right)"));

    m_now = new QLabel(tr("Nothing playing"));
    m_now->setObjectName(QStringLiteral("nowTitle"));
    m_time = new QLabel(QStringLiteral("0:00 / 0:00"));
    m_time->setObjectName(QStringLiteral("muted"));
    auto *nowBox = new QVBoxLayout;
    nowBox->setSpacing(0);
    nowBox->addStretch();
    nowBox->addWidget(m_now);
    nowBox->addWidget(m_time);
    nowBox->addStretch();
    auto *nowWidget = new QWidget;
    nowWidget->setLayout(nowBox);
    nowWidget->setFixedWidth(230);

    m_seek = new WaveformSeek;
    m_seek->setEnabled(false);

    m_volIcon = new QLabel;
    m_volume = new QSlider(Qt::Horizontal);
    m_volume->setRange(0, 100);
    m_volume->setFixedWidth(90);
    m_volume->setToolTip(tr("Volume"));

    m_autoplay = new QCheckBox(tr("Auto-play"));
    m_autoplay->setToolTip(tr("Start playing as soon as you select a recording: handy for auditioning a batch "
                              "with the arrow keys."));

    auto *h = new QHBoxLayout(this);
    h->setContentsMargins(14, 8, 14, 8);
    h->setSpacing(6);
    h->addWidget(m_backBtn);
    h->addWidget(m_playBtn);
    h->addWidget(m_fwdBtn);
    h->addWidget(m_stopBtn);
    h->addSpacing(10);
    h->addWidget(nowWidget);
    h->addSpacing(6);
    h->addWidget(m_seek, 1);
    h->addSpacing(14);
    h->addWidget(m_volIcon);
    h->addWidget(m_volume);
    h->addSpacing(14);
    h->addWidget(m_autoplay);

    connect(m_playBtn, &QToolButton::clicked, this, &PlayerBar::togglePlayRequested);
    connect(m_stopBtn, &QToolButton::clicked, this, &PlayerBar::stop);
    connect(m_backBtn, &QToolButton::clicked, this, [this] { seekBy(-5000); });
    connect(m_fwdBtn, &QToolButton::clicked, this, [this] { seekBy(5000); });
    connect(m_seek, &WaveformSeek::seekRequested, this, &PlayerBar::seekToFraction);

    connect(m_player, &QMediaPlayer::positionChanged, this, [this](qint64 pos) {
        const qint64 d = m_player->duration();
        // A start position requested before the media was ready: apply it once it's playing.
        if (m_pendingFraction >= 0 && d > 0) {
            const qint64 target = qint64(m_pendingFraction * d);
            m_pendingFraction = -1;
            m_player->setPosition(target);
            return;
        }
        const double progress = d > 0 ? double(pos) / d : 0.0;
        m_seek->setProgress(progress);
        updateTime(pos);
        emit progressChanged(m_fp, progress);
    });
    connect(m_player, &QMediaPlayer::durationChanged, this, [this](qint64 d) {
        updateTime(m_player->position());
        if (d > 0 && !m_fp.isEmpty())
            emit durationKnown(m_fp, d);
    });
    connect(m_player, &QMediaPlayer::playbackStateChanged, this, [this] { refreshIcons(); });
    connect(m_player, &QMediaPlayer::errorOccurred, this, [this](QMediaPlayer::Error, const QString &msg) {
        emit errorMessage(tr("Playback error: %1").arg(msg));
    });
    connect(m_volume, &QSlider::valueChanged, this, [this](int v) {
        m_output->setVolume(float(QAudio::convertVolume(v / 100.0, QAudio::LogarithmicVolumeScale,
                                                         QAudio::LinearVolumeScale)));
    });

    refreshIcons();
    setVolume(80);
}

void PlayerBar::changeEvent(QEvent *e)
{
    if (e->type() == QEvent::PaletteChange)
        refreshIcons();
    QWidget::changeEvent(e);
}

void PlayerBar::refreshIcons()
{
    const QColor fg = palette().color(QPalette::ButtonText);
    const bool playing = m_player->playbackState() == QMediaPlayer::PlayingState;
    m_playBtn->setIcon(Icons::icon(playing ? Icons::Pause : Icons::Play, Qt::white));
    m_stopBtn->setIcon(Icons::icon(Icons::Stop, fg));
    m_backBtn->setIcon(Icons::icon(Icons::Back, fg));
    m_fwdBtn->setIcon(Icons::icon(Icons::Forward, fg));
    m_volIcon->setPixmap(Icons::icon(Icons::Volume, palette().color(QPalette::PlaceholderText)).pixmap(18, 18));
}

void PlayerBar::play(const QString &path, const QString &title, const QString &fingerprint,
                     const QByteArray &waveform, double startFraction)
{
    m_fp = fingerprint;
    m_pendingFraction = startFraction > 0 ? startFraction : -1;
    m_seek->setEnabled(true);
    m_seek->setWaveform(waveform);
    m_seek->setProgress(startFraction > 0 ? startFraction : 0);
    m_player->setSource(QUrl::fromLocalFile(path));
    setNowPlaying(title);
    m_player->play();
}

void PlayerBar::setWaveform(const QString &fingerprint, const QByteArray &waveform)
{
    if (fingerprint == m_fp)
        m_seek->setWaveform(waveform);
}

void PlayerBar::togglePlay()
{
    if (m_player->playbackState() == QMediaPlayer::PlayingState)
        m_player->pause();
    else if (hasMedia())
        m_player->play();
}

void PlayerBar::stop() { m_player->stop(); }

void PlayerBar::unload()
{
    m_player->stop();
    m_player->setSource(QUrl());
    m_fp.clear();
    m_pendingFraction = -1;
    m_seek->setWaveform({});
    m_seek->setProgress(-1);
    m_seek->setEnabled(false);
    setNowPlaying(tr("Nothing playing"));
    m_time->setText(QStringLiteral("0:00 / 0:00"));
}

void PlayerBar::seekBy(qint64 ms)
{
    if (!hasMedia())
        return;
    const qint64 d = m_player->duration();
    qint64 pos = m_player->position() + ms;
    pos = qMax<qint64>(0, d > 0 ? qMin(pos, d) : pos);
    m_player->setPosition(pos);
}

void PlayerBar::seekToFraction(double fraction)
{
    if (!hasMedia())
        return;
    const qint64 d = m_player->duration();
    if (d > 0)
        m_player->setPosition(qint64(qBound(0.0, fraction, 1.0) * d));
    else
        m_pendingFraction = fraction;
}

bool PlayerBar::isPlaying() const { return m_player->playbackState() == QMediaPlayer::PlayingState; }
int PlayerBar::volume() const { return m_volume->value(); }
void PlayerBar::setVolume(int v) { m_volume->setValue(v); }
bool PlayerBar::autoplay() const { return m_autoplay->isChecked(); }
void PlayerBar::setAutoplay(bool on) { m_autoplay->setChecked(on); }

void PlayerBar::updateTime(qint64 pos)
{
    m_time->setText(QStringLiteral("%1 / %2").arg(Meta::formatDuration(pos),
                                                  Meta::formatDuration(m_player->duration())));
}

void PlayerBar::setNowPlaying(const QString &title)
{
    m_title = title;
    m_now->setText(m_now->fontMetrics().elidedText(title, Qt::ElideRight, 225));
    m_now->setToolTip(title);
}

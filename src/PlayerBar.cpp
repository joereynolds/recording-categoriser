#include "PlayerBar.h"

#include "Recording.h"

#include <QAudioOutput>
#include <QCheckBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QMouseEvent>
#include <QSlider>
#include <QStyle>
#include <QStyleOptionSlider>
#include <QToolButton>
#include <QUrl>
#include <functional>

namespace {
// A slider that jumps straight to where you click instead of paging.
class SeekSlider : public QSlider {
public:
    using QSlider::QSlider;
    std::function<void(int)> onJump;

protected:
    void mousePressEvent(QMouseEvent *e) override
    {
        if (e->button() == Qt::LeftButton && maximum() > minimum()) {
            QStyleOptionSlider opt;
            initStyleOption(&opt);
            const QRect handle = style()->subControlRect(QStyle::CC_Slider, &opt, QStyle::SC_SliderHandle, this);
            const QPoint p = e->position().toPoint();
            if (!handle.contains(p)) {
                const int v = QStyle::sliderValueFromPosition(minimum(), maximum(), p.x() - handle.width() / 2,
                                                              width() - handle.width());
                setValue(v);
                if (onJump)
                    onJump(v);
            }
        }
        QSlider::mousePressEvent(e);
    }
};
} // namespace

PlayerBar::PlayerBar(QWidget *parent) : QWidget(parent)
{
    m_player = new QMediaPlayer(this);
    m_output = new QAudioOutput(this);
    m_player->setAudioOutput(m_output);

    auto mkButton = [this](QStyle::StandardPixmap icon, const QString &tip) {
        auto *b = new QToolButton;
        b->setIcon(style()->standardIcon(icon));
        b->setToolTip(tip);
        b->setAutoRaise(true);
        b->setIconSize(QSize(22, 22));
        return b;
    };
    m_playBtn = mkButton(QStyle::SP_MediaPlay, tr("Play / pause (Space)"));
    auto *stopBtn = mkButton(QStyle::SP_MediaStop, tr("Stop"));
    auto *backBtn = mkButton(QStyle::SP_MediaSeekBackward, tr("Back 5 s (Left)"));
    auto *fwdBtn = mkButton(QStyle::SP_MediaSeekForward, tr("Forward 5 s (Right)"));

    m_now = new QLabel(tr("Nothing playing"));
    m_now->setMinimumWidth(80);
    m_now->setMaximumWidth(280);
    m_now->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);

    auto *seek = new SeekSlider(Qt::Horizontal);
    m_pos = seek;
    m_pos->setRange(0, 0);
    m_pos->setMinimumWidth(120);
    m_time = new QLabel(QStringLiteral("0:00 / 0:00"));
    m_time->setMinimumWidth(m_time->fontMetrics().horizontalAdvance(QStringLiteral("00:00:00 / 00:00:00")));
    m_time->setAlignment(Qt::AlignRight | Qt::AlignVCenter);

    auto *volIcon = new QLabel;
    volIcon->setPixmap(style()->standardIcon(QStyle::SP_MediaVolume).pixmap(16, 16));
    m_volume = new QSlider(Qt::Horizontal);
    m_volume->setRange(0, 100);
    m_volume->setFixedWidth(90);
    m_volume->setToolTip(tr("Volume"));

    m_autoplay = new QCheckBox(tr("Auto-play on select"));
    m_autoplay->setToolTip(tr("Start playing as soon as you select a recording: handy for quickly auditioning a batch."));

    auto *h = new QHBoxLayout(this);
    h->setContentsMargins(8, 4, 8, 4);
    h->addWidget(m_playBtn);
    h->addWidget(stopBtn);
    h->addWidget(backBtn);
    h->addWidget(fwdBtn);
    h->addSpacing(6);
    h->addWidget(m_now);
    h->addSpacing(6);
    h->addWidget(m_pos, 1);
    h->addWidget(m_time);
    h->addSpacing(10);
    h->addWidget(volIcon);
    h->addWidget(m_volume);
    h->addSpacing(10);
    h->addWidget(m_autoplay);

    connect(m_playBtn, &QToolButton::clicked, this, &PlayerBar::togglePlayRequested);
    connect(stopBtn, &QToolButton::clicked, this, &PlayerBar::stop);
    connect(backBtn, &QToolButton::clicked, this, [this] { seekBy(-5000); });
    connect(fwdBtn, &QToolButton::clicked, this, [this] { seekBy(5000); });

    connect(m_player, &QMediaPlayer::positionChanged, this, [this](qint64 pos) {
        if (!m_pos->isSliderDown())
            m_pos->setValue(int(pos));
        updateTime(pos);
    });
    connect(m_player, &QMediaPlayer::durationChanged, this, [this](qint64 d) {
        m_pos->setRange(0, int(d));
        updateTime(m_player->position());
        if (d > 0 && !m_fp.isEmpty())
            emit durationKnown(m_fp, d);
    });
    connect(m_player, &QMediaPlayer::playbackStateChanged, this, [this](QMediaPlayer::PlaybackState s) {
        m_playBtn->setIcon(style()->standardIcon(s == QMediaPlayer::PlayingState ? QStyle::SP_MediaPause
                                                                                 : QStyle::SP_MediaPlay));
    });
    connect(m_player, &QMediaPlayer::errorOccurred, this, [this](QMediaPlayer::Error, const QString &msg) {
        emit errorMessage(tr("Playback error: %1").arg(msg));
    });
    connect(m_pos, &QSlider::sliderMoved, this, [this](int v) { updateTime(v); });
    connect(m_pos, &QSlider::sliderReleased, this, [this] { m_player->setPosition(m_pos->value()); });
    seek->onJump = [this](int v) { m_player->setPosition(v); };
    connect(m_volume, &QSlider::valueChanged, this, [this](int v) {
        m_output->setVolume(float(QAudio::convertVolume(v / 100.0, QAudio::LogarithmicVolumeScale,
                                                         QAudio::LinearVolumeScale)));
    });

    setVolume(80);
}

void PlayerBar::play(const QString &path, const QString &title, const QString &fingerprint)
{
    m_fp = fingerprint;
    m_player->setSource(QUrl::fromLocalFile(path));
    setNowPlaying(title);
    m_player->play();
}

void PlayerBar::togglePlay()
{
    if (m_player->playbackState() == QMediaPlayer::PlayingState)
        m_player->pause();
    else if (hasMedia())
        m_player->play();
}

void PlayerBar::stop() { m_player->stop(); }

void PlayerBar::seekBy(qint64 ms)
{
    if (!hasMedia())
        return;
    const qint64 d = m_player->duration();
    qint64 pos = m_player->position() + ms;
    pos = qMax<qint64>(0, d > 0 ? qMin(pos, d) : pos);
    m_player->setPosition(pos);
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
    m_now->setText(m_now->fontMetrics().elidedText(title, Qt::ElideRight, m_now->maximumWidth()));
    m_now->setToolTip(title);
}

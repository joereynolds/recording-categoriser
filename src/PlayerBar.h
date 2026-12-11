#pragma once

#include <QMediaPlayer>
#include <QWidget>

class QAudioOutput;
class QCheckBox;
class QLabel;
class QSlider;
class QToolButton;

class PlayerBar : public QWidget {
    Q_OBJECT
public:
    explicit PlayerBar(QWidget *parent = nullptr);

    void play(const QString &path, const QString &title, const QString &fingerprint);
    void togglePlay();
    void stop();
    void seekBy(qint64 ms);

    bool isPlaying() const;
    bool hasMedia() const { return !m_fp.isEmpty(); }
    QString currentFingerprint() const { return m_fp; }

    int volume() const;
    void setVolume(int v);
    bool autoplay() const;
    void setAutoplay(bool on);

signals:
    void togglePlayRequested();          // play button pressed
    void durationKnown(const QString &fingerprint, qint64 ms);
    void errorMessage(const QString &message);

private:
    void updateTime(qint64 pos);
    void setNowPlaying(const QString &title);

    QMediaPlayer *m_player;
    QAudioOutput *m_output;
    QToolButton *m_playBtn;
    QSlider *m_pos;
    QLabel *m_time;
    QLabel *m_now;
    QSlider *m_volume;
    QCheckBox *m_autoplay;
    QString m_fp;
    QString m_title;
};

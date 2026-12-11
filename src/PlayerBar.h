#pragma once

#include <QMediaPlayer>
#include <QWidget>

class QAudioOutput;
class QCheckBox;
class QLabel;
class QSlider;
class QToolButton;
class WaveformSeek;

class PlayerBar : public QWidget {
    Q_OBJECT
public:
    explicit PlayerBar(QWidget *parent = nullptr);

    // startFraction: where to start, 0..1 of the recording.
    void play(const QString &path, const QString &title, const QString &fingerprint,
              const QByteArray &waveform, double startFraction = 0);
    void setWaveform(const QString &fingerprint, const QByteArray &waveform);
    void unload(); // stop and forget the current file (e.g. it was deleted)
    void togglePlay();
    void stop();
    void seekBy(qint64 ms);
    void seekToFraction(double fraction);

    bool isPlaying() const;
    bool hasMedia() const { return !m_fp.isEmpty(); }
    QString currentFingerprint() const { return m_fp; }

    int volume() const;
    void setVolume(int v);
    bool autoplay() const;
    void setAutoplay(bool on);

signals:
    void togglePlayRequested(); // play button pressed
    void durationKnown(const QString &fingerprint, qint64 ms);
    void progressChanged(const QString &fingerprint, double progress);
    void errorMessage(const QString &message);

protected:
    void changeEvent(QEvent *e) override;

private:
    void refreshIcons();
    void updateTime(qint64 pos);
    void setNowPlaying(const QString &title);

    QMediaPlayer *m_player;
    QAudioOutput *m_output;
    QToolButton *m_playBtn;
    QToolButton *m_stopBtn;
    QToolButton *m_backBtn;
    QToolButton *m_fwdBtn;
    WaveformSeek *m_seek;
    QLabel *m_time;
    QLabel *m_now;
    QLabel *m_volIcon;
    QSlider *m_volume;
    QCheckBox *m_autoplay;
    QString m_fp;
    QString m_title;
    double m_pendingFraction = -1;
};

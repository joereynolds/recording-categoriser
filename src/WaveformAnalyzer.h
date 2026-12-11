#pragma once

#include <QList>
#include <QObject>
#include <QPair>
#include <QTimer>
#include <QVector>

class QAudioDecoder;

// Decodes recordings one at a time in the background, producing a waveform
// (Waveform::Buckets peak values) and an exact duration for each.
class WaveformAnalyzer : public QObject {
    Q_OBJECT
public:
    using Item = QPair<QString, QString>; // fingerprint, path
    explicit WaveformAnalyzer(QObject *parent = nullptr);

    void enqueue(const QList<Item> &items);
    void clear();
    int pending() const { return int(m_queue.size()) + (m_current.isEmpty() ? 0 : 1); }

signals:
    // peaks is empty if the file couldn't be decoded.
    void analysed(const QString &fingerprint, qint64 durationMs, const QByteArray &peaks);

private:
    void next();
    void startDecoding();
    void resetDecoder();
    void onBufferReady();
    void finish(bool ok);
    void addFramePeak(float peak);
    QByteArray buildPeaks() const;

    QAudioDecoder *m_decoder = nullptr; // fresh per file: reusing one emits stale signals
    QTimer m_watchdog;
    QList<Item> m_queue;
    Item m_item;
    QString m_current;

    QVector<float> m_blocks;
    float m_blockPeak = 0;
    qint64 m_blockFrames = 0;
    qint64 m_framesPerBlock = 0;
    qint64 m_totalFrames = 0;
    int m_sampleRate = 0;
};

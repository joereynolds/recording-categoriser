#include "WaveformAnalyzer.h"

#include "Waveform.h"

#include <QAudioBuffer>
#include <QAudioDecoder>
#include <QUrl>
#include <cmath>

WaveformAnalyzer::WaveformAnalyzer(QObject *parent) : QObject(parent)
{
    m_watchdog.setSingleShot(true);
    m_watchdog.setInterval(20000);
    connect(&m_watchdog, &QTimer::timeout, this, [this] { finish(m_totalFrames > 0); });
}

void WaveformAnalyzer::resetDecoder()
{
    if (m_decoder) {
        m_decoder->disconnect(this);
        m_decoder->stop();
        m_decoder->deleteLater();
    }
    m_decoder = new QAudioDecoder(this);
    connect(m_decoder, &QAudioDecoder::bufferReady, this, &WaveformAnalyzer::onBufferReady);
    connect(m_decoder, &QAudioDecoder::finished, this, [this] { finish(true); });
    connect(m_decoder, qOverload<QAudioDecoder::Error>(&QAudioDecoder::error), this,
            [this](QAudioDecoder::Error) { finish(m_totalFrames > 0); });
}

void WaveformAnalyzer::enqueue(const QList<Item> &items)
{
    m_queue.append(items);
    if (m_current.isEmpty())
        QMetaObject::invokeMethod(this, &WaveformAnalyzer::next, Qt::QueuedConnection);
}

void WaveformAnalyzer::clear() { m_queue.clear(); }

void WaveformAnalyzer::next()
{
    if (!m_current.isEmpty() || m_queue.isEmpty())
        return;
    m_item = m_queue.takeFirst();
    m_current = m_item.first;
    startDecoding();
}

void WaveformAnalyzer::startDecoding()
{
    if (m_current.isEmpty())
        return;
    resetDecoder();
    m_blocks.clear();
    m_blockPeak = 0;
    m_blockFrames = 0;
    m_framesPerBlock = 0;
    m_totalFrames = 0;
    m_sampleRate = 0;

    // Decode in the file's own format. Asking the FFmpeg backend to resample
    // (e.g. to 8 kHz mono) silently stalls on MP3s in Qt 6.11.
    m_decoder->setSource(QUrl::fromLocalFile(m_item.second));
    m_watchdog.start();
    m_decoder->start();
}

void WaveformAnalyzer::addFramePeak(float peak)
{
    m_blockPeak = std::max(m_blockPeak, peak);
    if (++m_blockFrames >= m_framesPerBlock) {
        m_blocks.append(m_blockPeak);
        m_blockPeak = 0;
        m_blockFrames = 0;
    }
}

void WaveformAnalyzer::onBufferReady()
{
    while (m_decoder->bufferAvailable()) {
        const QAudioBuffer buf = m_decoder->read();
        if (!buf.isValid())
            continue;
        const QAudioFormat fmt = buf.format();
        const int ch = std::max(1, fmt.channelCount());
        const qint64 frames = buf.frameCount();
        if (m_sampleRate == 0) {
            m_sampleRate = fmt.sampleRate();
            m_framesPerBlock = std::max(1, m_sampleRate / 100); // 10 ms blocks
        }

        auto scan = [&](auto *data, auto toFloat) {
            for (qint64 f = 0; f < frames; ++f) {
                float peak = 0;
                for (int c = 0; c < ch; ++c)
                    peak = std::max(peak, std::fabs(toFloat(data[f * ch + c])));
                addFramePeak(peak);
            }
        };
        switch (fmt.sampleFormat()) {
        case QAudioFormat::Float:
            scan(buf.constData<float>(), [](float v) { return v; });
            break;
        case QAudioFormat::Int16:
            scan(buf.constData<qint16>(), [](qint16 v) { return v / 32768.0f; });
            break;
        case QAudioFormat::Int32:
            scan(buf.constData<qint32>(), [](qint32 v) { return float(v / 2147483648.0); });
            break;
        case QAudioFormat::UInt8:
            scan(buf.constData<quint8>(), [](quint8 v) { return (int(v) - 128) / 128.0f; });
            break;
        default:
            break;
        }
        m_totalFrames += frames;
    }
    m_watchdog.start();
}

QByteArray WaveformAnalyzer::buildPeaks() const
{
    const int n = Waveform::Buckets;
    const int size = int(m_blocks.size());
    QVector<float> buckets(n, 0.0f);
    float maxPeak = 0;
    for (int i = 0; i < n && size > 0; ++i) {
        const int from = int(qint64(i) * size / n);
        const int to = std::min(size, std::max(from + 1, int(qint64(i + 1) * size / n)));
        for (int j = from; j < to; ++j)
            buckets[i] = std::max(buckets[i], m_blocks[j]);
        maxPeak = std::max(maxPeak, buckets[i]);
    }
    QByteArray out(n, '\0');
    for (int i = 0; i < n; ++i) {
        // Normalise per recording (quiet phone takes still read clearly), and
        // lift the low end a little so detail isn't lost.
        const float v = maxPeak > 0 ? std::pow(buckets[i] / maxPeak, 0.7f) : 0.0f;
        out[i] = char(std::clamp(int(std::lround(v * 255)), 0, 255));
    }
    return out;
}

void WaveformAnalyzer::finish(bool ok)
{
    if (m_current.isEmpty())
        return;
    m_watchdog.stop();
    const QString fp = m_current;
    m_current.clear();
    if (m_blockFrames > 0)
        m_blocks.append(m_blockPeak);

    qint64 ms = 0;
    QByteArray peaks;
    if (ok && m_sampleRate > 0 && m_totalFrames > 0) {
        ms = m_totalFrames * 1000 / m_sampleRate;
        peaks = buildPeaks();
    }
    m_blocks.clear();
    emit analysed(fp, ms, peaks);
    QMetaObject::invokeMethod(this, &WaveformAnalyzer::next, Qt::QueuedConnection);
}

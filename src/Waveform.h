#pragma once

#include <QByteArray>
#include <QStyledItemDelegate>
#include <QWidget>

namespace Waveform {

constexpr int Buckets = 512; // peaks stored per recording, 0..255 each

// Draws mirrored bars. progress < 0: all bars in `rest`; otherwise bars before
// the progress point use `played`.
void paint(QPainter *p, const QRectF &r, const QByteArray &peaks, const QColor &played,
           const QColor &rest, double progress, double barWidth = 2, double gap = 1);

} // namespace Waveform

// The list's waveform column.
class WaveformDelegate : public QStyledItemDelegate {
    Q_OBJECT
public:
    using QStyledItemDelegate::QStyledItemDelegate;
    void paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const override;
    QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const override;
};

// A clickable / draggable waveform used as a seek bar.
class WaveformSeek : public QWidget {
    Q_OBJECT
public:
    explicit WaveformSeek(QWidget *parent = nullptr);
    void setWaveform(const QByteArray &peaks);
    void setProgress(double progress); // -1 = not playing
    QSize sizeHint() const override { return QSize(240, 44); }
    QSize minimumSizeHint() const override { return QSize(80, 28); }

signals:
    void seekRequested(double fraction);

protected:
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *e) override;
    void mouseMoveEvent(QMouseEvent *e) override;
    void mouseReleaseEvent(QMouseEvent *e) override;
    void leaveEvent(QEvent *) override;

private:
    QRectF waveRect() const;
    double fractionAt(double x) const;
    QByteArray m_peaks;
    double m_progress = -1;
    double m_hover = -1;
    bool m_dragging = false;
};

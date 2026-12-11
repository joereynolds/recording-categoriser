#include "Waveform.h"

#include "Recording.h"
#include "RecordingModel.h"
#include "Theme.h"

#include <QApplication>
#include <QMouseEvent>
#include <QPainter>

namespace Waveform {

void paint(QPainter *p, const QRectF &r, const QByteArray &peaks, const QColor &played,
           const QColor &rest, double progress, double barWidth, double gap)
{
    if (r.width() < 4 || r.height() < 2)
        return;
    p->save();
    p->setRenderHint(QPainter::Antialiasing, true);
    p->setPen(Qt::NoPen);
    const double mid = r.center().y();

    if (peaks.size() < 2) {
        // Not analysed yet (empty) or undecodable (1 byte): a plain line.
        const QRectF line(r.left(), mid - 1, r.width(), 2);
        p->setBrush(rest);
        p->drawRoundedRect(line, 1, 1);
        if (progress > 0) {
            p->setBrush(played);
            p->drawRoundedRect(QRectF(line.left(), line.top(), line.width() * qMin(progress, 1.0), 2), 1, 1);
        }
        p->restore();
        return;
    }

    const double step = barWidth + gap;
    const int n = qMax(1, int(r.width() / step));
    const double half = r.height() / 2.0;
    const int size = int(peaks.size());
    const auto *d = reinterpret_cast<const uchar *>(peaks.constData());
    for (int i = 0; i < n; ++i) {
        const int from = int(qint64(i) * size / n);
        const int to = qMin(size, qMax(from + 1, int(qint64(i + 1) * size / n)));
        int v = 0;
        for (int j = from; j < to; ++j)
            v = qMax(v, int(d[j]));
        const double h = qMax(1.0, v / 255.0 * half);
        const bool isPlayed = progress >= 0 && (i + 0.5) / n <= progress;
        p->setBrush(isPlayed ? played : rest);
        p->drawRoundedRect(QRectF(r.left() + i * step, mid - h, barWidth, 2 * h), barWidth / 2, barWidth / 2);
    }
    p->restore();
}

} // namespace Waveform

// ---------------------------------------------------------------- delegate

void WaveformDelegate::paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const
{
    QStyleOptionViewItem opt(option);
    initStyleOption(&opt, index);
    opt.text.clear();
    opt.icon = QIcon();
    const QWidget *w = opt.widget;
    (w ? w->style() : QApplication::style())->drawControl(QStyle::CE_ItemViewItem, &opt, painter, w);

    const QByteArray peaks = index.data(RecordingModel::WaveformRole).toByteArray();
    const double progress = index.data(RecordingModel::ProgressRole).toDouble();
    const int label = index.data(RecordingModel::ColorLabelRole).toInt();
    const bool selected = opt.state & QStyle::State_Selected;
    const bool discarded = index.data(RecordingModel::StatusRole).toInt() == Meta::Discard;

    QColor base = label > 0 ? Meta::colorValue(label) : Theme::accent();
    if (selected)
        base = opt.palette.color(QPalette::HighlightedText);
    QColor played = base;
    QColor rest = base;
    if (progress >= 0) {
        rest.setAlpha(selected ? 110 : 80);
    } else {
        rest.setAlpha(discarded ? 70 : (selected ? 230 : 175));
    }
    const QRectF r = QRectF(opt.rect).adjusted(6, 6, -6, -6);
    Waveform::paint(painter, r, peaks, played, rest, progress);
}

QSize WaveformDelegate::sizeHint(const QStyleOptionViewItem &, const QModelIndex &) const
{
    return QSize(160, 30);
}

// ---------------------------------------------------------------- seek bar

WaveformSeek::WaveformSeek(QWidget *parent) : QWidget(parent)
{
    setMouseTracking(true);
    setCursor(Qt::PointingHandCursor);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    setFixedHeight(44);
}

void WaveformSeek::setWaveform(const QByteArray &peaks)
{
    m_peaks = peaks;
    update();
}

void WaveformSeek::setProgress(double progress)
{
    if (m_dragging)
        return;
    m_progress = progress;
    update();
}

QRectF WaveformSeek::waveRect() const
{
    return QRectF(rect()).adjusted(2, 4, -2, -4);
}

double WaveformSeek::fractionAt(double x) const
{
    const QRectF r = waveRect();
    return qBound(0.0, (x - r.left()) / r.width(), 1.0);
}

void WaveformSeek::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    const QColor accent = palette().color(QPalette::Highlight);
    QColor rest = palette().color(QPalette::Text);
    QColor played = accent;
    if (m_progress < 0) {
        rest = accent;
        rest.setAlpha(150);
    } else {
        rest.setAlpha(60);
    }
    if (!isEnabled())
        played = rest = palette().color(QPalette::Disabled, QPalette::Text);
    Waveform::paint(&p, waveRect(), m_peaks, played, rest, m_progress, 2, 1);

    if (m_hover >= 0 && isEnabled()) {
        const QRectF r = waveRect();
        const double x = r.left() + m_hover * r.width();
        QColor c = palette().color(QPalette::Text);
        c.setAlpha(140);
        p.setPen(QPen(c, 1));
        p.drawLine(QPointF(x, r.top()), QPointF(x, r.bottom()));
    }
}

void WaveformSeek::mousePressEvent(QMouseEvent *e)
{
    if (e->button() != Qt::LeftButton)
        return;
    m_dragging = true;
    m_progress = fractionAt(e->position().x());
    update();
    emit seekRequested(m_progress);
}

void WaveformSeek::mouseMoveEvent(QMouseEvent *e)
{
    m_hover = fractionAt(e->position().x());
    if (m_dragging) {
        m_progress = m_hover;
        emit seekRequested(m_progress);
    }
    update();
}

void WaveformSeek::mouseReleaseEvent(QMouseEvent *)
{
    m_dragging = false;
}

void WaveformSeek::leaveEvent(QEvent *)
{
    m_hover = -1;
    update();
}

#include "StarRating.h"

#include <QMouseEvent>
#include <QPainter>

StarRating::StarRating(QWidget *parent) : QWidget(parent)
{
    setMouseTracking(true);
    setCursor(Qt::PointingHandCursor);
    setToolTip(tr("Click a star to rate. Click the same star again to clear. (Keys 0–5 in the list.)"));
    setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
}

int StarRating::starSize() const { return fontMetrics().height() + 8; }
QSize StarRating::sizeHint() const { return QSize(starSize() * 5, starSize()); }

void StarRating::setRating(int rating)
{
    m_rating = qBound(0, rating, 5);
    update();
}

int StarRating::starAt(const QPoint &p) const
{
    return qBound(1, p.x() / starSize() + 1, 5);
}

void StarRating::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    QFont f = font();
    f.setPixelSize(starSize() - 4);
    p.setFont(f);
    const int s = starSize();
    const int shown = m_hover > 0 ? m_hover : m_rating;
    const QColor gold = isEnabled() ? QColor(230, 170, 25) : palette().color(QPalette::Disabled, QPalette::Text);
    QColor off = palette().color(QPalette::Mid);
    for (int i = 0; i < 5; ++i) {
        const bool on = i < shown;
        QColor c = on ? gold : off;
        if (m_hover > 0 && on)
            c = c.lighter(115);
        p.setPen(c);
        p.drawText(QRect(i * s, 0, s, s), Qt::AlignCenter, on ? QStringLiteral("★") : QStringLiteral("☆"));
    }
}

void StarRating::mousePressEvent(QMouseEvent *e)
{
    if (e->button() != Qt::LeftButton)
        return;
    const int n = starAt(e->position().toPoint());
    const int newRating = (n == m_rating) ? 0 : n;
    setRating(newRating);
    emit ratingChanged(newRating);
}

void StarRating::mouseMoveEvent(QMouseEvent *e)
{
    m_hover = starAt(e->position().toPoint());
    update();
}

void StarRating::leaveEvent(QEvent *)
{
    m_hover = 0;
    update();
}

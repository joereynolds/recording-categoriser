#include "RatingDelegate.h"

#include "Recording.h"
#include "RecordingModel.h"

#include <QApplication>
#include <QPainter>
#include <QPainterPath>
#include <QtMath>

namespace {

constexpr int kPad = 6;

int starSize(const QFontMetrics &fm) { return fm.height() + 2; }

QPainterPath starPath(const QRectF &r)
{
    const QPointF c = r.center();
    const double outer = r.width() / 2.0;
    const double inner = outer * 0.45;
    QPainterPath path;
    for (int i = 0; i < 10; ++i) {
        const double radius = (i % 2 == 0) ? outer : inner;
        const double angle = -M_PI / 2 + i * M_PI / 5;
        const QPointF p(c.x() + radius * std::cos(angle), c.y() + radius * std::sin(angle) + outer * 0.08);
        if (i == 0)
            path.moveTo(p);
        else
            path.lineTo(p);
    }
    path.closeSubpath();
    return path;
}

} // namespace

int RatingDelegate::widthNeeded(const QFontMetrics &fm)
{
    return 5 * starSize(fm) + 2 * kPad;
}

int RatingDelegate::starAt(const QRect &cellRect, const QFontMetrics &fm, int x)
{
    const int s = starSize(fm);
    const int rel = x - (cellRect.left() + kPad);
    if (rel < 0 || rel >= 5 * s)
        return 0;
    return rel / s + 1;
}

void RatingDelegate::setHover(const QModelIndex &index, int stars)
{
    m_hoverIndex = stars > 0 ? QPersistentModelIndex(index) : QPersistentModelIndex();
    m_hoverStars = stars;
}

void RatingDelegate::paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const
{
    QStyleOptionViewItem opt(option);
    initStyleOption(&opt, index);
    opt.text.clear();
    const QWidget *w = opt.widget;
    (w ? w->style() : QApplication::style())->drawControl(QStyle::CE_ItemViewItem, &opt, painter, w);

    const int rating = index.data(RecordingModel::SortRole).toInt();
    const bool hovering = m_hoverStars > 0 && m_hoverIndex == index;
    const int shown = hovering ? m_hoverStars : rating;
    const bool selected = opt.state & QStyle::State_Selected;
    const bool discarded = index.data(RecordingModel::StatusRole).toInt() == Meta::Discard;

    QColor gold(230, 170, 25);
    if (hovering)
        gold = gold.lighter(115);
    if (discarded && !hovering)
        gold.setAlpha(120);
    QColor empty = selected ? opt.palette.color(QPalette::HighlightedText) : opt.palette.color(QPalette::Text);
    empty.setAlpha(hovering ? 130 : (rating > 0 || selected ? 70 : 38)); // unrated rows stay quiet

    const int s = starSize(opt.fontMetrics);
    const int y = opt.rect.top() + (opt.rect.height() - s) / 2;
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);
    for (int i = 0; i < 5; ++i) {
        const QRectF r(opt.rect.left() + kPad + i * s + 1.5, y + 1.5, s - 3, s - 3);
        const QPainterPath star = starPath(r);
        if (i < shown) {
            painter->setPen(Qt::NoPen);
            painter->setBrush(gold);
        } else {
            painter->setPen(QPen(empty, 1.2));
            painter->setBrush(Qt::NoBrush);
        }
        painter->drawPath(star);
    }
    painter->restore();
}

QSize RatingDelegate::sizeHint(const QStyleOptionViewItem &option, const QModelIndex &) const
{
    return QSize(widthNeeded(option.fontMetrics), starSize(option.fontMetrics) + 8);
}

QPixmap RatingDelegate::starsPixmap(int filled, int starPx, qreal dpr)
{
    QPixmap pm(QSize(5 * starPx, starPx) * dpr);
    pm.setDevicePixelRatio(dpr);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    for (int i = 0; i < 5; ++i) {
        const QRectF r(i * starPx + 1, 1, starPx - 2, starPx - 2);
        if (i < filled) {
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(230, 170, 25));
        } else {
            p.setPen(QPen(QColor(128, 128, 128, 150), 1.1));
            p.setBrush(Qt::NoBrush);
        }
        p.drawPath(starPath(r));
    }
    return pm;
}

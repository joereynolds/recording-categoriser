#pragma once

#include <QPersistentModelIndex>
#include <QPixmap>
#include <QStyledItemDelegate>

// Paints the Rating column as five stars and previews the rating under the
// mouse. Clicks are handled by RecordingTable, which uses starAt().
class RatingDelegate : public QStyledItemDelegate {
    Q_OBJECT
public:
    using QStyledItemDelegate::QStyledItemDelegate;

    void paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const override;
    QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const override;

    // 1..5 for the star under x in a cell with this rect, 0 if not on a star.
    static int starAt(const QRect &cellRect, const QFontMetrics &fm, int x);
    static int widthNeeded(const QFontMetrics &fm);
    // A row of five stars, `filled` of them gold, for use as an icon.
    static QPixmap starsPixmap(int filled, int starPx, qreal dpr);

    void setHover(const QModelIndex &index, int stars); // stars 0 = no hover
    QModelIndex hoverIndex() const { return m_hoverIndex; }

private:
    QPersistentModelIndex m_hoverIndex;
    int m_hoverStars = 0;
};

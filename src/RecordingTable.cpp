#include "RecordingTable.h"

#include "RatingDelegate.h"
#include "RecordingModel.h"

#include <QKeyEvent>
#include <QMouseEvent>

void RecordingTable::keyPressEvent(QKeyEvent *e)
{
    const auto mods = e->modifiers() & ~Qt::KeypadModifier;
    if (mods == Qt::NoModifier) {
        switch (e->key()) {
        case Qt::Key_Space:  emit togglePlayRequested(); return;
        case Qt::Key_Return:
        case Qt::Key_Enter:  emit playFromStartRequested(); return;
        case Qt::Key_Left:   emit seekRequested(-5000); return;
        case Qt::Key_Right:  emit seekRequested(5000); return;
        default:
            if (e->key() >= Qt::Key_0 && e->key() <= Qt::Key_5) {
                emit rateRequested(e->key() - Qt::Key_0);
                return;
            }
        }
    }
    QTableView::keyPressEvent(e);
}

void RecordingTable::setRatingDelegate(RatingDelegate *d)
{
    m_ratingDelegate = d;
    setItemDelegateForColumn(RecordingModel::ColRating, d);
    setMouseTracking(true);
}

int RecordingTable::ratingStarAt(const QPoint &pos, QModelIndex *index) const
{
    const QModelIndex idx = indexAt(pos);
    if (!m_ratingDelegate || !idx.isValid() || idx.column() != RecordingModel::ColRating)
        return 0;
    if (index)
        *index = idx;
    return RatingDelegate::starAt(visualRect(idx), fontMetrics(), pos.x());
}

void RecordingTable::setRatingHover(const QModelIndex &index, int stars)
{
    if (!m_ratingDelegate)
        return;
    const QModelIndex old = m_ratingDelegate->hoverIndex();
    m_ratingDelegate->setHover(index, stars);
    if (old.isValid())
        viewport()->update(visualRect(old));
    if (index.isValid())
        viewport()->update(visualRect(index));
    viewport()->setCursor(stars > 0 ? Qt::PointingHandCursor : Qt::ArrowCursor);
}

void RecordingTable::mouseMoveEvent(QMouseEvent *e)
{
    QModelIndex idx;
    const int stars = ratingStarAt(e->position().toPoint(), &idx);
    setRatingHover(idx, stars);
    QTableView::mouseMoveEvent(e);
}

void RecordingTable::leaveEvent(QEvent *e)
{
    setRatingHover(QModelIndex(), 0);
    QTableView::leaveEvent(e);
}

void RecordingTable::mousePressEvent(QMouseEvent *e)
{
    if (e->button() == Qt::LeftButton && e->modifiers() == Qt::NoModifier) {
        QModelIndex idx;
        if (const int stars = ratingStarAt(e->position().toPoint(), &idx)) {
            // Rate in place without changing the selection.
            emit ratingClicked(idx, stars);
            return;
        }
    }
    QTableView::mousePressEvent(e);
    if (e->button() != Qt::LeftButton || e->modifiers() != Qt::NoModifier)
        return;
    const QPoint pos = e->position().toPoint();
    const QModelIndex idx = indexAt(pos);
    if (!idx.isValid() || idx.column() != RecordingModel::ColWaveform)
        return;
    const QRect r = visualRect(idx).adjusted(6, 0, -6, 0);
    if (r.width() > 0)
        emit waveformClicked(idx, qBound(0.0, (pos.x() - r.left()) / double(r.width()), 1.0));
}

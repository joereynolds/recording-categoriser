#include "RecordingTable.h"

#include "Icons.h"
#include "RatingDelegate.h"
#include "RecordingModel.h"

#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QToolTip>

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
}

QRect RecordingTable::deleteButtonRect(int row) const
{
    if (row < 0 || row >= model()->rowCount())
        return {};
    const int h = rowHeight(row);
    const int size = qMin(28, h - 4);
    return QRect(viewport()->width() - size - 10, rowViewportPosition(row) + (h - size) / 2, size, size);
}

void RecordingTable::setHoverRow(int row, bool overButton)
{
    if (row == m_hoverRow && overButton == m_overDelete)
        return;
    auto rowRect = [this](int r) {
        return r < 0 ? QRect() : QRect(0, rowViewportPosition(r), viewport()->width(), rowHeight(r));
    };
    viewport()->update(rowRect(m_hoverRow));
    m_hoverRow = row;
    m_overDelete = overButton;
    viewport()->update(rowRect(m_hoverRow));
}

void RecordingTable::paintEvent(QPaintEvent *e)
{
    QTableView::paintEvent(e);
    const QRect r = deleteButtonRect(m_hoverRow);
    if (r.isNull())
        return;
    QPainter p(viewport());
    p.setRenderHint(QPainter::Antialiasing);
    const bool selected = selectionModel()->isRowSelected(m_hoverRow, QModelIndex());
    QColor bg = m_overDelete ? QColor(214, 96, 96) : palette().color(selected ? QPalette::Highlight : QPalette::Base);
    p.setPen(m_overDelete ? Qt::NoPen : QPen(palette().color(QPalette::Mid), 1));
    p.setBrush(bg);
    p.drawRoundedRect(QRectF(r).adjusted(0.5, 0.5, -0.5, -0.5), 7, 7);
    const QColor fg = m_overDelete ? QColor(Qt::white) : (selected ? palette().color(QPalette::HighlightedText) : QColor(214, 96, 96));
    Icons::icon(Icons::Trash, fg).paint(&p, r.adjusted(5, 5, -5, -5));
}

bool RecordingTable::viewportEvent(QEvent *e)
{
    if (e->type() == QEvent::ToolTip) {
        auto *he = static_cast<QHelpEvent *>(e);
        if (deleteButtonRect(m_hoverRow).contains(he->pos())) {
            QToolTip::showText(he->globalPos(), tr("Move to Trash (Del)"), viewport());
            return true;
        }
    }
    return QTableView::viewportEvent(e);
}

void RecordingTable::mouseMoveEvent(QMouseEvent *e)
{
    QModelIndex idx;
    const QPoint pos = e->position().toPoint();
    const int stars = ratingStarAt(pos, &idx);
    setRatingHover(idx, stars);
    const int row = rowAt(pos.y());
    const bool overButton = deleteButtonRect(row).contains(pos);
    setHoverRow(row, overButton);
    viewport()->setCursor(stars > 0 || overButton ? Qt::PointingHandCursor : Qt::ArrowCursor);
    QTableView::mouseMoveEvent(e);
}

void RecordingTable::leaveEvent(QEvent *e)
{
    setRatingHover(QModelIndex(), 0);
    setHoverRow(-1, false);
    QTableView::leaveEvent(e);
}

void RecordingTable::mousePressEvent(QMouseEvent *e)
{
    if (e->button() == Qt::LeftButton && e->modifiers() == Qt::NoModifier) {
        const QPoint pos = e->position().toPoint();
        const int row = rowAt(pos.y());
        if (deleteButtonRect(row).contains(pos)) {
            emit deleteClicked(model()->index(row, 0));
            return;
        }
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

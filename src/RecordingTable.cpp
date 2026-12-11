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
        case Qt::Key_E:      emit archiveRequested(); return;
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

QRect RecordingTable::buttonRect(int row, HoverButton which) const
{
    if (row < 0 || row >= model()->rowCount() || which == NoButton)
        return {};
    const int h = rowHeight(row);
    const int size = qMin(28, h - 4);
    const int slot = which == DeleteButton ? 0 : 1; // counted from the right edge
    return QRect(viewport()->width() - 10 - size - slot * (size + 6), rowViewportPosition(row) + (h - size) / 2,
                 size, size);
}

RecordingTable::HoverButton RecordingTable::buttonAt(int row, const QPoint &pos) const
{
    for (HoverButton b : {DeleteButton, ArchiveButton})
        if (buttonRect(row, b).contains(pos))
            return b;
    return NoButton;
}

void RecordingTable::setHoverRow(int row, HoverButton over)
{
    if (row == m_hoverRow && over == m_overButton)
        return;
    auto rowRect = [this](int r) {
        return r < 0 ? QRect() : QRect(0, rowViewportPosition(r), viewport()->width(), rowHeight(r));
    };
    viewport()->update(rowRect(m_hoverRow));
    m_hoverRow = row;
    m_overButton = over;
    viewport()->update(rowRect(m_hoverRow));
}

void RecordingTable::paintHoverButton(QPainter &p, const QRect &r, bool hot, bool selected, int icon,
                                      const QColor &accent)
{
    p.setPen(hot ? Qt::NoPen : QPen(palette().color(QPalette::Mid), 1));
    p.setBrush(hot ? accent : palette().color(selected ? QPalette::Highlight : QPalette::Base));
    p.drawRoundedRect(QRectF(r).adjusted(0.5, 0.5, -0.5, -0.5), 7, 7);
    const QColor fg = hot ? QColor(Qt::white) : (selected ? palette().color(QPalette::HighlightedText) : accent);
    Icons::icon(Icons::Name(icon), fg).paint(&p, r.adjusted(5, 5, -5, -5));
}

void RecordingTable::paintEvent(QPaintEvent *e)
{
    QTableView::paintEvent(e);
    if (buttonRect(m_hoverRow, DeleteButton).isNull())
        return;
    QPainter p(viewport());
    p.setRenderHint(QPainter::Antialiasing);
    const bool selected = selectionModel()->isRowSelected(m_hoverRow, QModelIndex());
    paintHoverButton(p, buttonRect(m_hoverRow, ArchiveButton), m_overButton == ArchiveButton, selected,
                     Icons::Archive, palette().color(QPalette::Highlight).darker(selected ? 140 : 100));
    paintHoverButton(p, buttonRect(m_hoverRow, DeleteButton), m_overButton == DeleteButton, selected,
                     Icons::Trash, QColor(214, 96, 96));
}

bool RecordingTable::viewportEvent(QEvent *e)
{
    if (e->type() == QEvent::ToolTip) {
        auto *he = static_cast<QHelpEvent *>(e);
        const HoverButton b = buttonAt(m_hoverRow, he->pos());
        if (b != NoButton) {
            const bool archived = model()->index(m_hoverRow, 0).data(RecordingModel::ArchivedRole).toBool();
            QToolTip::showText(he->globalPos(),
                               b == DeleteButton ? tr("Move to Trash (Del)")
                                                 : archived ? tr("Unarchive (E)") : tr("Archive (E)"),
                               viewport());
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
    const HoverButton over = buttonAt(row, pos);
    setHoverRow(row, over);
    viewport()->setCursor(stars > 0 || over != NoButton ? Qt::PointingHandCursor : Qt::ArrowCursor);
    QTableView::mouseMoveEvent(e);
}

void RecordingTable::leaveEvent(QEvent *e)
{
    setRatingHover(QModelIndex(), 0);
    setHoverRow(-1, NoButton);
    QTableView::leaveEvent(e);
}

void RecordingTable::mousePressEvent(QMouseEvent *e)
{
    if (e->button() == Qt::LeftButton && e->modifiers() == Qt::NoModifier) {
        const QPoint pos = e->position().toPoint();
        const int row = rowAt(pos.y());
        switch (buttonAt(row, pos)) {
        case DeleteButton: emit deleteClicked(model()->index(row, 0)); return;
        case ArchiveButton: emit archiveClicked(model()->index(row, 0)); return;
        case NoButton: break;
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

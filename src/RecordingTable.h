#pragma once

#include <QTableView>

class RatingDelegate;

// Table with music-friendly keys: Space play/pause, Enter play from start,
// 0-5 rate the selection, Left/Right seek.
class RecordingTable : public QTableView {
    Q_OBJECT
public:
    using QTableView::QTableView;
    void setRatingDelegate(RatingDelegate *d);

signals:
    void togglePlayRequested();
    void playFromStartRequested();
    void rateRequested(int stars);
    void seekRequested(qint64 ms);
    void waveformClicked(const QModelIndex &index, double fraction);
    void ratingClicked(const QModelIndex &index, int stars);
    void deleteClicked(const QModelIndex &index);

protected:
    void keyPressEvent(QKeyEvent *e) override;
    void mousePressEvent(QMouseEvent *e) override;
    void mouseMoveEvent(QMouseEvent *e) override;
    void leaveEvent(QEvent *e) override;
    void paintEvent(QPaintEvent *e) override;
    bool viewportEvent(QEvent *e) override;

private:
    int ratingStarAt(const QPoint &pos, QModelIndex *index) const;
    void setRatingHover(const QModelIndex &index, int stars);
    QRect deleteButtonRect(int row) const;
    void setHoverRow(int row, bool overButton);
    RatingDelegate *m_ratingDelegate = nullptr;
    int m_hoverRow = -1;
    bool m_overDelete = false;
};

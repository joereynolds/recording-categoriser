#pragma once

#include <QTableView>

// Table with music-friendly keys: Space play/pause, Enter play from start,
// 0-5 rate the selection, Left/Right seek.
class RecordingTable : public QTableView {
    Q_OBJECT
public:
    using QTableView::QTableView;

signals:
    void togglePlayRequested();
    void playFromStartRequested();
    void rateRequested(int stars);
    void seekRequested(qint64 ms);

protected:
    void keyPressEvent(QKeyEvent *e) override;
};

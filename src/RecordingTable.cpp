#include "RecordingTable.h"

#include <QKeyEvent>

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

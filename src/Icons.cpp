#include "Icons.h"

#include <QPainter>
#include <QPainterPath>
#include <QPixmap>

namespace Icons {

static void draw(QPainter &p, Name n, const QColor &c)
{
    QPen pen(c, 2.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    p.setPen(pen);
    p.setBrush(Qt::NoBrush);

    switch (n) {
    case Play: {
        QPainterPath path;
        path.moveTo(8, 5.5);
        path.lineTo(19, 12);
        path.lineTo(8, 18.5);
        path.closeSubpath();
        p.setBrush(c);
        p.drawPath(path);
        break;
    }
    case Pause:
        p.setPen(Qt::NoPen);
        p.setBrush(c);
        p.drawRoundedRect(QRectF(6.5, 5, 4, 14), 1.2, 1.2);
        p.drawRoundedRect(QRectF(13.5, 5, 4, 14), 1.2, 1.2);
        break;
    case Stop:
        p.setPen(Qt::NoPen);
        p.setBrush(c);
        p.drawRoundedRect(QRectF(6.5, 6.5, 11, 11), 2, 2);
        break;
    case Back:
    case Forward: {
        QPainterPath path;
        path.moveTo(12, 7);
        path.lineTo(4.5, 12);
        path.lineTo(12, 17);
        path.closeSubpath();
        path.moveTo(19.5, 7);
        path.lineTo(12, 12);
        path.lineTo(19.5, 17);
        path.closeSubpath();
        if (n == Forward)
            path = QTransform(-1, 0, 0, 1, 24, 0).map(path);
        p.setPen(QPen(c, 1.2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.setBrush(c);
        p.drawPath(path);
        break;
    }
    case Folder: {
        QPainterPath f;
        f.moveTo(3.5, 17.5);
        f.lineTo(3.5, 6.5);
        f.quadTo(3.5, 5, 5, 5);
        f.lineTo(9, 5);
        f.lineTo(11, 7.5);
        f.lineTo(19, 7.5);
        f.quadTo(20.5, 7.5, 20.5, 9);
        f.lineTo(20.5, 17.5);
        f.quadTo(20.5, 19, 19, 19);
        f.lineTo(5, 19);
        f.quadTo(3.5, 19, 3.5, 17.5);
        p.drawPath(f);
        break;
    }
    case Refresh: {
        QPainterPath a;
        a.moveTo(20, 12);
        a.arcTo(QRectF(4, 4, 16, 16), 0, -270);
        a.cubicTo(14.3, 4, 16.5, 5, 18.1, 6.6);
        a.lineTo(20, 8.5);
        p.drawPath(a);
        p.drawPolyline(QPolygonF({QPointF(20, 4), QPointF(20, 8.5), QPointF(15.5, 8.5)}));
        break;
    }
    case Help: {
        p.drawEllipse(QRectF(3, 3, 18, 18));
        QPainterPath q;
        q.moveTo(9.3, 9.5);
        q.cubicTo(9.6, 6.9, 14.6, 6.9, 14.6, 9.8);
        q.cubicTo(14.6, 11.7, 12, 12, 12, 13.6);
        p.drawPath(q);
        p.setPen(QPen(c, 2.6, Qt::SolidLine, Qt::RoundCap));
        p.drawPoint(QPointF(12, 16.8));
        break;
    }
    case Contrast: {
        p.drawEllipse(QRectF(3.5, 3.5, 17, 17));
        QPainterPath half;
        half.moveTo(12, 3.5);
        half.arcTo(QRectF(3.5, 3.5, 17, 17), 90, -180);
        half.closeSubpath();
        p.setPen(Qt::NoPen);
        p.setBrush(c);
        p.drawPath(half);
        break;
    }
    case Volume: {
        QPainterPath s;
        s.moveTo(4, 9.5);
        s.lineTo(7.5, 9.5);
        s.lineTo(12, 5.5);
        s.lineTo(12, 18.5);
        s.lineTo(7.5, 14.5);
        s.lineTo(4, 14.5);
        s.closeSubpath();
        p.setBrush(c);
        p.drawPath(s);
        p.setBrush(Qt::NoBrush);
        p.drawArc(QRectF(10, 8, 8, 8), -55 * 16, 110 * 16);
        p.drawArc(QRectF(8, 4.5, 15, 15), -55 * 16, 110 * 16);
        break;
    }
    case Search:
        p.drawEllipse(QRectF(4.5, 4.5, 12, 12));
        p.drawLine(QPointF(15, 15), QPointF(19.5, 19.5));
        break;
    case Archive: {
        p.drawRoundedRect(QRectF(3.5, 4.5, 17, 4.5), 1.2, 1.2);
        QPainterPath box;
        box.moveTo(5, 9);
        box.lineTo(5, 18.5);
        box.quadTo(5, 20, 6.5, 20);
        box.lineTo(17.5, 20);
        box.quadTo(19, 20, 19, 18.5);
        box.lineTo(19, 9);
        p.drawPath(box);
        p.drawLine(QPointF(10, 13), QPointF(14, 13));
        break;
    }
    case Trash: {
        p.drawLine(QPointF(4, 7), QPointF(20, 7));
        p.drawPolyline(QPolygonF({QPointF(9, 7), QPointF(9, 4.5), QPointF(15, 4.5), QPointF(15, 7)}));
        QPainterPath body;
        body.moveTo(6, 7);
        body.lineTo(7, 18.5);
        body.quadTo(7.1, 20, 8.6, 20);
        body.lineTo(15.4, 20);
        body.quadTo(16.9, 20, 17, 18.5);
        body.lineTo(18, 7);
        p.drawPath(body);
        p.drawLine(QPointF(10, 11), QPointF(10, 16));
        p.drawLine(QPointF(14, 11), QPointF(14, 16));
        break;
    }
    case Pencil: {
        QPainterPath pen;
        pen.moveTo(5, 19);
        pen.lineTo(6, 15);
        pen.lineTo(16, 5);
        pen.lineTo(19, 8);
        pen.lineTo(9, 18);
        pen.closeSubpath();
        p.drawPath(pen);
        p.drawLine(QPointF(13.5, 7.5), QPointF(16.5, 10.5));
        break;
    }
    case Music:
        p.setBrush(c);
        p.drawEllipse(QRectF(4, 15, 6, 5));
        p.drawEllipse(QRectF(14, 13, 6, 5));
        p.setBrush(Qt::NoBrush);
        p.drawPolyline(QPolygonF({QPointF(10, 17.5), QPointF(10, 6), QPointF(20, 4), QPointF(20, 15.5)}));
        break;
    }
}

QIcon icon(Name name, const QColor &color)
{
    QIcon ic;
    QColor disabled = color;
    disabled.setAlphaF(0.35f);
    for (int scale : {1, 2, 3}) {
        for (int pass = 0; pass < 2; ++pass) {
            QPixmap pm(24 * scale, 24 * scale);
            pm.setDevicePixelRatio(scale);
            pm.fill(Qt::transparent);
            QPainter p(&pm);
            p.setRenderHint(QPainter::Antialiasing);
            draw(p, name, pass == 0 ? color : disabled);
            p.end();
            ic.addPixmap(pm, pass == 0 ? QIcon::Normal : QIcon::Disabled);
        }
    }
    return ic;
}

} // namespace Icons

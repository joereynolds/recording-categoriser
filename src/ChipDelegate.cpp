#include "ChipDelegate.h"

#include "Recording.h"
#include "RecordingModel.h"

#include <QApplication>
#include <QPainter>

static QFont chipFont(const QFont &base)
{
    QFont f = base;
    f.setBold(false);
    f.setItalic(false);
    f.setPointSizeF(base.pointSizeF() * 0.9);
    return f;
}

void ChipDelegate::paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const
{
    QStyleOptionViewItem opt(option);
    initStyleOption(&opt, index);
    const QStringList texts = index.data(RecordingModel::ChipTextsRole).toStringList();
    const QVariantList colors = index.data(RecordingModel::ChipColorsRole).toList();

    opt.text.clear();
    opt.icon = QIcon();
    const QWidget *w = opt.widget;
    QStyle *style = w ? w->style() : QApplication::style();
    style->drawControl(QStyle::CE_ItemViewItem, &opt, painter, w);

    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);
    const QFont f = chipFont(opt.font);
    painter->setFont(f);
    const QFontMetrics fm(f);
    const int h = fm.height() + 4;
    const int y = opt.rect.top() + (opt.rect.height() - h) / 2;
    const int right = opt.rect.right() - 4;
    int x = opt.rect.left() + 4;

    for (int i = 0; i < texts.size(); ++i) {
        QString t = texts.at(i);
        int cw = fm.horizontalAdvance(t) + 14;
        if (i == 0 && x + cw > right && right - x > 24) { // always show the first chip, elided
            cw = right - x;
            t = fm.elidedText(t, Qt::ElideRight, cw - 10);
        }
        if (x + cw > right) {
            const QString more = QStringLiteral("+%1").arg(texts.size() - i);
            painter->setPen(opt.palette.color(QPalette::Text));
            painter->drawText(QRect(x, y, right - x + 4, h), Qt::AlignLeft | Qt::AlignVCenter, more);
            break;
        }
        const QColor c = colors.value(i).value<QColor>();
        const QRectF r(x, y, cw, h);
        painter->setPen(Qt::NoPen);
        painter->setBrush(c);
        painter->drawRoundedRect(r, h / 2.0, h / 2.0);
        QColor tc = Meta::textColorOn(c);
        tc.setAlpha(c.alpha());
        painter->setPen(tc);
        painter->drawText(r, Qt::AlignCenter, t);
        x += cw + 4;
    }
    painter->restore();
}

QSize ChipDelegate::sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const
{
    const QFontMetrics fm(chipFont(option.font));
    int width = 8;
    for (const QString &t : index.data(RecordingModel::ChipTextsRole).toStringList())
        width += fm.horizontalAdvance(t) + 18;
    return QSize(width, fm.height() + 10);
}

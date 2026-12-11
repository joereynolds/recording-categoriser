#include "Recording.h"

#include "Theme.h"

#include <QFileInfo>
#include <QPainter>
#include <QPixmap>

QString Recording::displayTitle() const
{
    if (!title.trimmed().isEmpty())
        return title;
    return QFileInfo(fileName).completeBaseName();
}

void Recording::copyMetadataFrom(const Recording &o)
{
    title = o.title;
    status = o.status;
    rating = o.rating;
    color = o.color;
    musicalKey = o.musicalKey;
    bpm = o.bpm;
    notes = o.notes;
    tags = o.tags;
    archived = o.archived;
}

bool Recording::hasMetadata() const
{
    return !title.isEmpty() || status != 0 || rating != 0 || color != 0
        || !musicalKey.isEmpty() || bpm != 0 || !notes.isEmpty() || !tags.isEmpty() || archived;
}

namespace Meta {

QString statusName(int s)
{
    switch (s) {
    case Unsorted:   return QStringLiteral("Unsorted");
    case Idea:       return QStringLiteral("Idea");
    case Developing: return QStringLiteral("Developing");
    case Used:       return QStringLiteral("Used");
    case Discard:    return QStringLiteral("Discard");
    default:         return QString();
    }
}

QColor statusColor(int s)
{
    switch (s) {
    case Idea:       return QColor(74, 144, 217);
    case Developing: return QColor(232, 163, 61);
    case Used:       return QColor(76, 175, 106);
    case Discard:    return QColor(176, 80, 80);
    default:         return QColor(138, 143, 152);
    }
}

QString colorName(int c)
{
    static const char *names[ColorCount] = {"None", "Red", "Orange", "Yellow", "Green", "Blue", "Purple"};
    return (c >= 0 && c < ColorCount) ? QString::fromLatin1(names[c]) : QString();
}

QColor colorValue(int c)
{
    switch (c) {
    case 1: return QColor(229, 72, 77);
    case 2: return QColor(245, 140, 40);
    case 3: return QColor(240, 200, 40);
    case 4: return QColor(70, 180, 90);
    case 5: return QColor(60, 130, 230);
    case 6: return QColor(160, 90, 210);
    default: return QColor();
    }
}

QIcon dotIcon(const QColor &c, int size)
{
    QPixmap pm(size * 2, size * 2);
    pm.setDevicePixelRatio(2.0);
    pm.fill(Qt::transparent);
    if (c.isValid()) {
        QPainter p(&pm);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(c.darker(130));
        p.setBrush(c);
        p.drawEllipse(QRectF(1.5, 1.5, size - 3, size - 3));
    }
    return QIcon(pm);
}

QIcon colorIcon(int c)
{
    static QIcon cache[ColorCount];
    if (c < 0 || c >= ColorCount)
        c = 0;
    if (cache[c].isNull())
        cache[c] = dotIcon(colorValue(c));
    return cache[c];
}

QColor tagColor(const QString &tag)
{
    // FNV-1a: stable across runs, unlike qHash.
    quint32 h = 2166136261u;
    for (QChar ch : tag) {
        h ^= ch.unicode();
        h *= 16777619u;
    }
    if (Theme::isDark())
        return QColor::fromHsl(int(h % 360), 105, 92);
    return QColor::fromHsl(int(h % 360), 150, 192);
}

QColor textColorOn(const QColor &bg)
{
    return bg.lightness() > 140 ? QColor(25, 25, 25) : QColor(250, 250, 250);
}

QString normaliseTag(const QString &tag)
{
    return tag.simplified().toLower();
}

QStringList musicalKeys()
{
    static const QStringList roots = {"C", "C#/Db", "D", "D#/Eb", "E", "F",
                                      "F#/Gb", "G", "G#/Ab", "A", "A#/Bb", "B"};
    QStringList keys;
    for (const QString &r : roots)
        keys << r + " major";
    for (const QString &r : roots)
        keys << r + " minor";
    return keys;
}

QString formatDuration(qint64 ms)
{
    if (ms < 0)
        return QString();
    const qint64 total = ms / 1000;
    const qint64 h = total / 3600, m = (total / 60) % 60, s = total % 60;
    if (h > 0)
        return QStringLiteral("%1:%2:%3").arg(h).arg(m, 2, 10, QChar('0')).arg(s, 2, 10, QChar('0'));
    return QStringLiteral("%1:%2").arg(m).arg(s, 2, 10, QChar('0'));
}

QString stars(int rating)
{
    if (rating <= 0)
        return QString();
    return QString(rating, QChar(0x2605)) + QString(5 - rating, QChar(0x2606));
}

} // namespace Meta

// Characters that are awkward or illegal in file names on common systems
// (recordings often get synced to phones and other computers).
QString Meta::safeFileBase(const QString &text)
{
    QString s;
    static const QString separators = QStringLiteral("/\\:");
    static const QString dropped = QStringLiteral("*?\"<>|");
    for (const QChar c : text) {
        if (separators.contains(c))
            s += QStringLiteral(" - ");
        else if (!dropped.contains(c) && c.unicode() >= 32)
            s += c;
    }
    s = s.simplified();
    while (s.endsWith(QLatin1Char('-')))
        s = s.chopped(1).trimmed();
    while (s.endsWith(QLatin1Char('.')) || s.endsWith(QLatin1Char(' ')))
        s.chop(1);
    while (s.startsWith(QLatin1Char('.')))
        s.remove(0, 1);
    return s.left(200);
}


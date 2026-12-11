#pragma once

#include <QByteArray>
#include <QColor>
#include <QDateTime>
#include <QIcon>
#include <QString>
#include <QStringList>

// One audio file on disk plus the user's metadata about it.
struct Recording {
    // Facts about the file (re-derived on every scan)
    QString fingerprint;   // content hash: survives renames/moves
    QString path;          // absolute path
    QString fileName;
    QString relativeDir;   // folder relative to the library root ("" = root)
    qint64 size = 0;
    QDateTime recordedAt;
    qint64 durationMs = -1; // -1 = not analysed yet, 0 = unknown
    QByteArray waveform;    // Waveform::Buckets peaks; empty = not analysed, 1 byte = undecodable

    // User metadata (stored in the database)
    QString title;
    int status = 0;        // Meta::Status
    int rating = 0;        // 0..5
    int color = 0;         // Meta colour label index, 0 = none
    QString musicalKey;
    int bpm = 0;
    QString notes;
    QStringList tags;
    bool archived = false; // hidden from every view except "Archived"

    QString displayTitle() const;
    void copyMetadataFrom(const Recording &other);
    bool hasMetadata() const;
};

namespace Meta {

enum Status { Unsorted = 0, Idea, Developing, Used, Discard, StatusCount };
QString statusName(int status);
QColor statusColor(int status);

constexpr int ColorCount = 7; // 0 = none
QString colorName(int color);
QColor colorValue(int color);
QIcon colorIcon(int color);
QIcon dotIcon(const QColor &c, int size = 12);

QColor tagColor(const QString &tag);
QColor textColorOn(const QColor &background);
QString normaliseTag(const QString &tag);

QStringList musicalKeys();
QString formatDuration(qint64 ms);
QString stars(int rating);

// Turns a title into a file name that is safe on common systems ("" if nothing usable).
QString safeFileBase(const QString &text);

} // namespace Meta

#pragma once

#include "Recording.h"

#include <QFileInfo>
#include <QHash>
#include <QStringList>
#include <QVector>

struct ScanResult {
    QString root;
    QVector<Recording> recordings;   // file facts only, no metadata
    QStringList dirs;                // directories worth watching
    QHash<QString, QString> cache;   // "path|size|mtime" -> fingerprint
};

// Runs on a worker thread. Reads only; never modifies anything on disk.
ScanResult scanDirectory(const QString &root, const QHash<QString, QString> &fingerprintCache);

QString fingerprintFile(const QString &path, qint64 size);
QDateTime guessRecordedAt(const QFileInfo &fi);
const QStringList &audioExtensions();

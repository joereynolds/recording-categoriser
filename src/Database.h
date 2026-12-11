#pragma once

#include "Recording.h"

#include <QHash>
#include <QSqlDatabase>

// SQLite store for user metadata, kept outside the recordings folder
// (~/.local/share/music-idea-tagger/library.sqlite on Linux).
class Database {
public:
    bool open(QString *error = nullptr);
    QString filePath() const { return m_path; }

    // Keyed by fingerprint. Recording::path holds the last known path.
    QHash<QString, Recording> loadAll() const;
    bool save(const Recording &r);
    bool updatePath(const QString &fingerprint, const QString &path);
    bool saveDuration(const QString &fingerprint, const QString &path, qint64 ms);
    bool saveAnalysis(const QString &fingerprint, const QString &path, qint64 ms, const QByteArray &waveform);

private:
    QSqlDatabase db() const;
    QString m_path;
};

#include "Database.h"

#include <QSet>

#include <QDateTime>
#include <QDebug>
#include <QDir>
#include <QSqlError>
#include <QSqlQuery>
#include <QStandardPaths>
#include <QVariant>

static const char *kConnection = "library";

// A null QString binds as SQL NULL, which the NOT NULL text columns reject.
static QVariant text(const QString &s)
{
    return s.isNull() ? QVariant(QStringLiteral("")) : QVariant(s);
}

QSqlDatabase Database::db() const
{
    return QSqlDatabase::database(QString::fromLatin1(kConnection));
}

bool Database::open(QString *error)
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (!QDir().mkpath(dir)) {
        if (error)
            *error = QStringLiteral("Could not create %1").arg(dir);
        return false;
    }
    m_path = QDir(dir).filePath(QStringLiteral("library.sqlite"));

    QSqlDatabase d = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), QString::fromLatin1(kConnection));
    d.setDatabaseName(m_path);
    if (!d.open()) {
        if (error)
            *error = d.lastError().text();
        return false;
    }

    const char *schema[] = {
        "PRAGMA journal_mode=WAL",
        "PRAGMA foreign_keys=ON",
        "CREATE TABLE IF NOT EXISTS recordings ("
        "  fingerprint TEXT PRIMARY KEY,"
        "  last_path   TEXT,"
        "  title       TEXT NOT NULL DEFAULT '',"
        "  status      INTEGER NOT NULL DEFAULT 0,"
        "  rating      INTEGER NOT NULL DEFAULT 0,"
        "  color       INTEGER NOT NULL DEFAULT 0,"
        "  musical_key TEXT NOT NULL DEFAULT '',"
        "  bpm         INTEGER NOT NULL DEFAULT 0,"
        "  notes       TEXT NOT NULL DEFAULT '',"
        "  duration_ms INTEGER NOT NULL DEFAULT -1,"
        "  updated_at  TEXT)",
        "CREATE TABLE IF NOT EXISTS tags ("
        "  fingerprint TEXT NOT NULL REFERENCES recordings(fingerprint) ON DELETE CASCADE,"
        "  tag         TEXT NOT NULL,"
        "  PRIMARY KEY (fingerprint, tag))",
        "CREATE INDEX IF NOT EXISTS idx_tags_tag ON tags(tag)",
        "CREATE TABLE IF NOT EXISTS meta (key TEXT PRIMARY KEY, value TEXT)",
        "INSERT OR IGNORE INTO meta(key, value) VALUES ('schema_version', '1')",
    };
    QSqlQuery q(d);
    for (const char *stmt : schema) {
        if (!q.exec(QString::fromLatin1(stmt))) {
            if (error)
                *error = q.lastError().text();
            return false;
        }
    }

    // Later columns, added to older libraries in place.
    QSet<QString> columns;
    q.exec(QStringLiteral("PRAGMA table_info(recordings)"));
    while (q.next())
        columns.insert(q.value(1).toString());
    const struct { const char *name, *ddl, *version; } added[] = {
        {"waveform", "ALTER TABLE recordings ADD COLUMN waveform BLOB", "2"},                         // v2
        {"archived", "ALTER TABLE recordings ADD COLUMN archived INTEGER NOT NULL DEFAULT 0", "3"}, // v3
    };
    for (const auto &c : added) {
        if (columns.contains(QLatin1String(c.name)))
            continue;
        if (!q.exec(QString::fromLatin1(c.ddl))) {
            if (error)
                *error = q.lastError().text();
            return false;
        }
        q.exec(QStringLiteral("UPDATE meta SET value = '%1' WHERE key = 'schema_version'").arg(QLatin1String(c.version)));
    }
    return true;
}

QHash<QString, Recording> Database::loadAll() const
{
    QHash<QString, Recording> out;
    QSqlQuery q(db());
    q.exec(QStringLiteral("SELECT fingerprint, last_path, title, status, rating, color,"
                          " musical_key, bpm, notes, duration_ms, waveform, archived FROM recordings"));
    while (q.next()) {
        Recording r;
        r.fingerprint = q.value(0).toString();
        r.path = q.value(1).toString();
        r.title = q.value(2).toString();
        r.status = q.value(3).toInt();
        r.rating = q.value(4).toInt();
        r.color = q.value(5).toInt();
        r.musicalKey = q.value(6).toString();
        r.bpm = q.value(7).toInt();
        r.notes = q.value(8).toString();
        r.durationMs = q.value(9).toLongLong();
        r.waveform = q.value(10).toByteArray();
        r.archived = q.value(11).toInt() != 0;
        out.insert(r.fingerprint, r);
    }
    q.exec(QStringLiteral("SELECT fingerprint, tag FROM tags ORDER BY tag"));
    while (q.next()) {
        auto it = out.find(q.value(0).toString());
        if (it != out.end())
            it->tags << q.value(1).toString();
    }
    return out;
}

bool Database::save(const Recording &r)
{
    QSqlDatabase d = db();
    d.transaction();
    QSqlQuery q(d);
    q.prepare(QStringLiteral(
        "INSERT INTO recordings (fingerprint, last_path, title, status, rating, color,"
        "  musical_key, bpm, notes, duration_ms, updated_at, archived)"
        " VALUES (?,?,?,?,?,?,?,?,?,?,?,?)"
        " ON CONFLICT(fingerprint) DO UPDATE SET"
        "  last_path=excluded.last_path, title=excluded.title, status=excluded.status,"
        "  rating=excluded.rating, color=excluded.color, musical_key=excluded.musical_key,"
        "  bpm=excluded.bpm, notes=excluded.notes,"
        "  duration_ms=CASE WHEN excluded.duration_ms >= 0 THEN excluded.duration_ms"
        "                   ELSE recordings.duration_ms END,"
        "  updated_at=excluded.updated_at, archived=excluded.archived"));
    q.addBindValue(r.fingerprint);
    q.addBindValue(r.path);
    q.addBindValue(text(r.title));
    q.addBindValue(r.status);
    q.addBindValue(r.rating);
    q.addBindValue(r.color);
    q.addBindValue(text(r.musicalKey));
    q.addBindValue(r.bpm);
    q.addBindValue(text(r.notes));
    q.addBindValue(r.durationMs);
    q.addBindValue(QDateTime::currentDateTimeUtc().toString(Qt::ISODate));
    q.addBindValue(r.archived ? 1 : 0);
    bool ok = q.exec();

    QSqlQuery del(d);
    del.prepare(QStringLiteral("DELETE FROM tags WHERE fingerprint = ?"));
    del.addBindValue(r.fingerprint);
    ok = ok && del.exec();

    QSqlQuery ins(d);
    ins.prepare(QStringLiteral("INSERT OR IGNORE INTO tags (fingerprint, tag) VALUES (?, ?)"));
    for (const QString &tag : r.tags) {
        ins.addBindValue(r.fingerprint);
        ins.addBindValue(tag);
        ok = ok && ins.exec();
    }

    if (!ok) {
        qWarning() << "Failed to save metadata:" << q.lastError().text() << del.lastError().text()
                   << ins.lastError().text();
        d.rollback();
        return false;
    }
    return d.commit();
}

bool Database::saveDuration(const QString &fingerprint, const QString &path, qint64 ms)
{
    QSqlQuery q(db());
    q.prepare(QStringLiteral(
        "INSERT INTO recordings (fingerprint, last_path, duration_ms) VALUES (?,?,?)"
        " ON CONFLICT(fingerprint) DO UPDATE SET duration_ms=excluded.duration_ms,"
        " last_path=excluded.last_path"));
    q.addBindValue(fingerprint);
    q.addBindValue(path);
    q.addBindValue(ms);
    if (!q.exec()) {
        qWarning() << "Failed to save duration:" << q.lastError().text();
        return false;
    }
    return true;
}

bool Database::saveAnalysis(const QString &fingerprint, const QString &path, qint64 ms, const QByteArray &waveform)
{
    QSqlQuery q(db());
    q.prepare(QStringLiteral(
        "INSERT INTO recordings (fingerprint, last_path, duration_ms, waveform) VALUES (?,?,?,?)"
        " ON CONFLICT(fingerprint) DO UPDATE SET"
        "  duration_ms = CASE WHEN excluded.duration_ms > 0 THEN excluded.duration_ms"
        "                     ELSE MAX(recordings.duration_ms, 0) END,"
        "  waveform = excluded.waveform, last_path = excluded.last_path"));
    q.addBindValue(fingerprint);
    q.addBindValue(path);
    q.addBindValue(ms);
    q.addBindValue(waveform);
    if (!q.exec()) {
        qWarning() << "Failed to save waveform:" << q.lastError().text();
        return false;
    }
    return true;
}

bool Database::updatePath(const QString &fingerprint, const QString &path)
{
    QSqlQuery q(db());
    q.prepare(QStringLiteral("UPDATE recordings SET last_path = ? WHERE fingerprint = ?"));
    q.addBindValue(path);
    q.addBindValue(fingerprint);
    return q.exec();
}

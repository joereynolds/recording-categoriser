#include "Scanner.h"

#include <QCryptographicHash>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QRegularExpression>
#include <QSet>

const QStringList &audioExtensions()
{
    static const QStringList exts = {"m4a", "mp3", "wav", "aac", "ogg", "oga", "opus", "flac",
                                     "amr", "3gp", "3ga", "wma", "aif", "aiff", "caf"};
    return exts;
}

QString fingerprintFile(const QString &path, qint64 size)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return {};
    // Size + head + tail is fast and stable enough to identify a recording
    // even after it's renamed or moved.
    constexpr qint64 chunk = 64 * 1024;
    QCryptographicHash h(QCryptographicHash::Sha1);
    h.addData(QByteArray::number(size));
    h.addData(f.read(chunk));
    if (size > 2 * chunk && f.seek(size - chunk))
        h.addData(f.read(chunk));
    return QString::fromLatin1(h.result().toHex());
}

QDateTime guessRecordedAt(const QFileInfo &fi)
{
    // Phones usually put the date in the name; that survives copying better than mtime.
    // e.g. "Recording_20230501_123000", "2023-05-01 12.30.00", "Voice 230501_123000"
    static const QRegularExpression full(QStringLiteral(
        R"((?<!\d)(20\d\d)[-_.]?(0[1-9]|1[0-2])[-_.]?(0[1-9]|[12]\d|3[01])(?:[ _T.-]*([01]\d|2[0-3])[-_.:h]?([0-5]\d)(?:[-_.:m]?([0-5]\d))?)?)"));
    static const QRegularExpression shortForm(QStringLiteral(
        R"((?<!\d)(\d\d)(0[1-9]|1[0-2])(0[1-9]|[12]\d|3[01])[_-]([01]\d|2[0-3])([0-5]\d)([0-5]\d)(?!\d))"));

    auto build = [](int y, int mo, int d, int h, int mi, int s) {
        const QDate date(y, mo, d);
        if (!date.isValid())
            return QDateTime();
        QTime t(h, mi, s);
        if (!t.isValid())
            t = QTime(0, 0);
        return QDateTime(date, t);
    };

    const QString name = fi.completeBaseName();
    QRegularExpressionMatch m = full.match(name);
    if (m.hasMatch()) {
        const QDateTime dt = build(m.captured(1).toInt(), m.captured(2).toInt(), m.captured(3).toInt(),
                                   m.captured(4).toInt(), m.captured(5).toInt(), m.captured(6).toInt());
        if (dt.isValid())
            return dt;
    }
    m = shortForm.match(name);
    if (m.hasMatch()) {
        const QDateTime dt = build(2000 + m.captured(1).toInt(), m.captured(2).toInt(), m.captured(3).toInt(),
                                   m.captured(4).toInt(), m.captured(5).toInt(), m.captured(6).toInt());
        if (dt.isValid())
            return dt;
    }

    const QDateTime born = fi.birthTime();
    const QDateTime modified = fi.lastModified();
    if (born.isValid() && born < modified)
        return born;
    return modified;
}

ScanResult scanDirectory(const QString &root, const QHash<QString, QString> &fingerprintCache)
{
    ScanResult res;
    res.root = root;

    const QDir rootDir(root);
    const QSet<QString> exts(audioExtensions().cbegin(), audioExtensions().cend());
    QSet<QString> dirs{rootDir.absolutePath()};

    QDirIterator it(root, QDir::Files | QDir::Readable | QDir::NoDotAndDotDot,
                    QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QFileInfo fi = it.nextFileInfo();
        if (!exts.contains(fi.suffix().toLower()))
            continue;

        Recording r;
        r.path = fi.absoluteFilePath();
        r.fileName = fi.fileName();
        r.relativeDir = rootDir.relativeFilePath(fi.absolutePath());
        if (r.relativeDir == QLatin1String("."))
            r.relativeDir.clear();
        r.size = fi.size();

        const QString key = r.path + '|' + QString::number(r.size) + '|'
                          + QString::number(fi.lastModified().toMSecsSinceEpoch());
        QString fp = fingerprintCache.value(key);
        if (fp.isEmpty())
            fp = fingerprintFile(r.path, r.size);
        if (fp.isEmpty())
            continue;
        res.cache.insert(key, fp);
        r.fingerprint = fp;
        r.recordedAt = guessRecordedAt(fi);

        dirs.insert(fi.absolutePath());
        res.recordings.append(std::move(r));
    }
    res.dirs = QStringList(dirs.cbegin(), dirs.cend());
    return res;
}

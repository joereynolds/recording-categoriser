#include "RecordingModel.h"

#include <QBrush>
#include <QDir>
#include <QFileInfo>
#include <QFont>
#include <QSet>

#include "Theme.h"

RecordingModel::RecordingModel(QObject *parent) : QAbstractTableModel(parent) {}

int RecordingModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : int(m_items.size());
}

int RecordingModel::columnCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : ColCount;
}

QVariant RecordingModel::headerData(int section, Qt::Orientation o, int role) const
{
    if (o != Qt::Horizontal || role != Qt::DisplayRole)
        return {};
    switch (section) {
    case ColTitle:    return tr("Title");
    case ColWaveform: return tr("Waveform");
    case ColStatus:   return tr("Status");
    case ColTags:     return tr("Tags");
    case ColRating:   return tr("Rating");
    case ColLength:   return tr("Length");
    case ColRecorded: return tr("Recorded");
    case ColKey:      return tr("Key");
    case ColBpm:      return tr("BPM");
    case ColFile:     return tr("File");
    }
    return {};
}

QVariant RecordingModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_items.size())
        return {};
    const Recording &r = m_items.at(index.row());
    const int col = index.column();
    const bool discarded = r.status == Meta::Discard;

    switch (role) {
    case Qt::DisplayRole:
        switch (col) {
        case ColTitle:    return r.displayTitle();
        case ColStatus:   return Meta::statusName(r.status);
        case ColTags:     return r.tags.join(QStringLiteral(", "));
        case ColRating:   return Meta::stars(r.rating);
        case ColLength:   return r.durationMs == 0 ? QStringLiteral("?") : Meta::formatDuration(r.durationMs);
        case ColRecorded: return r.recordedAt.toString(QStringLiteral("yyyy-MM-dd  HH:mm"));
        case ColKey:      return r.musicalKey;
        case ColBpm:      return r.bpm > 0 ? QString::number(r.bpm) : QString();
        case ColFile:     return r.relativeDir.isEmpty() ? r.fileName : r.relativeDir + '/' + r.fileName;
        }
        break;
    case Qt::DecorationRole:
        if (col == ColTitle)
            return Meta::colorIcon(r.color);
        break;
    case Qt::BackgroundRole:
        if (r.color > 0) {
            QColor c = Meta::colorValue(r.color);
            c.setAlpha(Theme::isDark() ? 60 : 48);
            return QBrush(c);
        }
        break;
    case Qt::ForegroundRole:
        if (col == ColRating)
            return QColor(225, 165, 20, discarded ? 120 : 255);
        if (discarded)
            return QColor(128, 128, 128);
        break;
    case Qt::FontRole: {
        const bool playing = !m_playingFp.isEmpty() && r.fingerprint == m_playingFp;
        if (!playing && !discarded && col != ColTitle)
            break;
        QFont f;
        if (col == ColTitle || playing)
            f.setBold(true);
        if (discarded)
            f.setItalic(true);
        return f;
    }
    case Qt::TextAlignmentRole:
        if (col == ColLength || col == ColBpm)
            return int(Qt::AlignRight | Qt::AlignVCenter);
        break;
    case Qt::ToolTipRole:
        if (col == ColTitle && !r.notes.isEmpty())
            return r.notes;
        if (col == ColFile || col == ColTitle)
            return r.path;
        if (col == ColWaveform)
            return tr("Click to play from here");
        break;
    case SortRole:
        switch (col) {
        case ColTitle:    return r.displayTitle().toLower();
        case ColWaveform: return r.durationMs;
        case ColStatus:   return r.status;
        case ColTags:     return r.tags.join(' ');
        case ColRating:   return r.rating;
        case ColLength:   return r.durationMs;
        case ColRecorded: return r.recordedAt.toMSecsSinceEpoch();
        case ColKey:      return r.musicalKey;
        case ColBpm:      return r.bpm;
        case ColFile:     return r.path.toLower();
        }
        break;
    case ChipTextsRole:
        if (col == ColStatus)
            return QStringList{Meta::statusName(r.status)};
        if (col == ColTags)
            return r.tags;
        break;
    case ChipColorsRole: {
        QVariantList colors;
        if (col == ColStatus) {
            colors << Meta::statusColor(r.status);
        } else if (col == ColTags) {
            for (const QString &t : r.tags) {
                QColor c = Meta::tagColor(t);
                if (discarded)
                    c.setAlpha(110);
                colors << c;
            }
        }
        return colors;
    }
    case FingerprintRole:
        return r.fingerprint;
    case WaveformRole:
        return r.waveform;
    case ProgressRole:
        return (!m_playingFp.isEmpty() && r.fingerprint == m_playingFp) ? m_progress : -1.0;
    case ColorLabelRole:
        return r.color;
    case StatusRole:
        return r.status;
    case ArchivedRole:
        return r.archived;
    }
    return {};
}

void RecordingModel::setRecordings(QVector<Recording> items)
{
    beginResetModel();
    m_items = std::move(items);
    rebuildIndex();
    endResetModel();
}

void RecordingModel::rebuildIndex()
{
    m_rowsByFp.clear();
    for (int i = 0; i < m_items.size(); ++i)
        m_rowsByFp[m_items[i].fingerprint].append(i);
}

int RecordingModel::rowOfPath(const QString &path) const
{
    for (int i = 0; i < m_items.size(); ++i)
        if (m_items[i].path == path)
            return i;
    return -1;
}

void RecordingModel::setFilePath(int row, const QString &path)
{
    if (row < 0 || row >= m_items.size())
        return;
    Recording &r = m_items[row];
    const QFileInfo fi(path);
    // relativeDir is unchanged: renames stay in the same folder.
    r.path = fi.absoluteFilePath();
    r.fileName = fi.fileName();
    emit dataChanged(index(row, 0), index(row, ColCount - 1));
}

void RecordingModel::removePaths(const QSet<QString> &paths)
{
    for (int row = int(m_items.size()) - 1; row >= 0; --row) {
        if (!paths.contains(m_items[row].path))
            continue;
        beginRemoveRows(QModelIndex(), row, row);
        m_items.removeAt(row);
        endRemoveRows();
    }
    rebuildIndex();
}

int RecordingModel::rowOf(const QString &fingerprint) const
{
    auto it = m_rowsByFp.constFind(fingerprint);
    return it == m_rowsByFp.cend() || it->isEmpty() ? -1 : it->first();
}

void RecordingModel::emitRowChanged(const QString &fingerprint)
{
    for (int row : m_rowsByFp.value(fingerprint))
        emit dataChanged(index(row, 0), index(row, ColCount - 1));
}

void RecordingModel::updateRecording(const Recording &r)
{
    for (int row : m_rowsByFp.value(r.fingerprint))
        m_items[row].copyMetadataFrom(r);
    emitRowChanged(r.fingerprint);
}

void RecordingModel::setDuration(const QString &fingerprint, qint64 ms)
{
    for (int row : m_rowsByFp.value(fingerprint)) {
        m_items[row].durationMs = ms;
        emit dataChanged(index(row, ColLength), index(row, ColLength));
    }
}

void RecordingModel::setAnalysis(const QString &fingerprint, qint64 ms, const QByteArray &waveform)
{
    for (int row : m_rowsByFp.value(fingerprint)) {
        m_items[row].durationMs = ms;
        m_items[row].waveform = waveform;
        emit dataChanged(index(row, ColWaveform), index(row, ColLength));
    }
}

void RecordingModel::setPlaybackProgress(double progress)
{
    m_progress = progress;
    for (int row : m_rowsByFp.value(m_playingFp))
        emit dataChanged(index(row, ColWaveform), index(row, ColWaveform), {ProgressRole});
}

void RecordingModel::setPlaying(const QString &fingerprint)
{
    const QString old = m_playingFp;
    m_playingFp = fingerprint;
    if (fingerprint != old)
        m_progress = 0;
    if (!old.isEmpty())
        emitRowChanged(old);
    if (!fingerprint.isEmpty() && fingerprint != old)
        emitRowChanged(fingerprint);
}

void RecordingModel::addRecordings(const QVector<Recording> &items)
{
    if (items.isEmpty())
        return;
    const int first = int(m_items.size());
    beginInsertRows(QModelIndex(), first, first + int(items.size()) - 1);
    m_items += items;
    endInsertRows();
    rebuildIndex();
}

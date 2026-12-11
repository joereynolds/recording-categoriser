#pragma once

#include "Recording.h"

#include <QAbstractTableModel>
#include <QHash>
#include <QVector>

class RecordingModel : public QAbstractTableModel {
    Q_OBJECT
public:
    enum Column { ColTitle, ColWaveform, ColStatus, ColTags, ColRating, ColLength, ColRecorded,
                  ColKey, ColBpm, ColFile, ColCount };
    enum Roles { SortRole = Qt::UserRole + 1, ChipTextsRole, ChipColorsRole, FingerprintRole,
                 WaveformRole, ProgressRole, ColorLabelRole, StatusRole, ArchivedRole };

    explicit RecordingModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = {}) const override;
    int columnCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QVariant headerData(int section, Qt::Orientation o, int role) const override;

    void setRecordings(QVector<Recording> items);
    const QVector<Recording> &recordings() const { return m_items; }
    const Recording &at(int row) const { return m_items.at(row); }
    int rowOf(const QString &fingerprint) const;

    // Copies the metadata onto every row with this fingerprint (duplicates share metadata).
    void updateRecording(const Recording &r);
    void setDuration(const QString &fingerprint, qint64 ms);
    void setAnalysis(const QString &fingerprint, qint64 ms, const QByteArray &waveform);
    void setPlaying(const QString &fingerprint);
    int rowOfPath(const QString &path) const;
    void setFilePath(int row, const QString &path); // after a rename on disk
    void removePaths(const QSet<QString> &paths);
    void addRecordings(const QVector<Recording> &items);
    void setPlaybackProgress(double progress);

private:
    void emitRowChanged(const QString &fingerprint);
    void rebuildIndex();
    QVector<Recording> m_items;
    QHash<QString, QList<int>> m_rowsByFp;
    QString m_playingFp;
    double m_progress = 0;
};

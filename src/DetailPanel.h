#pragma once

#include "Recording.h"

#include <QWidget>

class FlowLayout;
class QComboBox;
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QSpinBox;
class QStringListModel;
class QTimer;
class QPushButton;
class StarRating;
class WaveformSeek;

// Right-hand editor for the current recording. Every change is emitted
// immediately via edited(); free-text fields are committed on focus loss,
// after a short pause in typing, or when flush() is called.
class DetailPanel : public QWidget {
    Q_OBJECT
public:
    explicit DetailPanel(QWidget *parent = nullptr);

    void setRecording(const Recording *r); // nullptr = nothing selected
    void refreshFacts(const Recording &r); // update duration/waveform without touching edits
    void setPlaybackProgress(const QString &fingerprint, double progress);
    void setKnownTags(const QStringList &tags);
    void flush();
    void focusTitle();
    void focusTagInput();
    void focusFileName(); // start renaming the file
    void showRenameError(const QString &message);

signals:
    void edited(const Recording &r);
    void playRequested();
    void showInFolderRequested(const QString &path);
    void seekRequested(double fraction);
    void renameFileRequested(const QString &newBaseName); // already validated
    void deleteRequested();
    void archiveRequested();

protected:
    void changeEvent(QEvent *e) override;
    bool eventFilter(QObject *obj, QEvent *e) override;

private:
    void refreshIcons();
    void commit();
    void commitNotes();
    void addTagsFromText(const QString &text);
    void rebuildTagChips();
    void updateFileInfo();
    QString fileNameProblem(const QString &base) const;
    void fileNameEdited();
    void updateUseTitle();

    Recording m_rec;
    bool m_has = false;
    bool m_loading = false;
    bool m_notesDirty = false;

    QLabel *m_empty;
    QWidget *m_form;
    QLineEdit *m_title;
    QLabel *m_fileInfo;
    QLabel *m_folder;
    QLineEdit *m_fileName;
    QLabel *m_suffix;
    QPushButton *m_useTitle;
    QLabel *m_renameError;
    WaveformSeek *m_wave;
    QPushButton *m_playButton;
    QPushButton *m_revealButton;
    QPushButton *m_deleteButton;
    QPushButton *m_archiveButton;
    QComboBox *m_status;
    StarRating *m_rating;
    QComboBox *m_color;
    QWidget *m_tagChips;
    FlowLayout *m_tagFlow;
    QLineEdit *m_tagInput;
    QStringListModel *m_tagModel;
    QComboBox *m_key;
    QSpinBox *m_bpm;
    QPlainTextEdit *m_notes;
    QTimer *m_notesTimer;
};

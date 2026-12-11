#pragma once

#include "Database.h"
#include "Scanner.h"
#include "Theme.h"

#include <QFutureWatcher>
#include <QMainWindow>
#include <functional>

class DetailPanel;
class FilterProxy;
class NoticeBar;
class PlayerBar;
class QFileSystemWatcher;
class QLabel;
class QLineEdit;
class QListWidget;
class QSplitter;
class QToolButton;
class WaveformAnalyzer;
class QStackedWidget;
class QTimer;
class RecordingModel;
class RecordingTable;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(const QString &initialDir = QString(), QWidget *parent = nullptr);
    void setRoot(const QString &dir);

protected:
    void closeEvent(QCloseEvent *e) override;
    void changeEvent(QEvent *e) override;

private:
    QWidget *buildSidebar();
    QWidget *buildWelcome();
    void buildToolbar();
    void restoreSettings(const QString &initialDir);
    void refreshIcons();
    void setTheme(Theme::Mode mode);
    void saveSettings();

    void chooseFolder();
    void startScan();
    void onScanFinished();

    void onCurrentChanged();
    void onDetailEdited(const Recording &r);
    void onDurationFound(const QString &fp, qint64 ms);
    void onAnalysed(const QString &fp, qint64 ms, const QByteArray &peaks);

    void scheduleSidebarRefresh();
    void refreshSidebar();
    void applyTagFilterFromList();
    void updateCountLabel();

    void togglePlay();
    void playCurrent();
    void playRecording(const Recording &r, double startFraction = 0);
    void playAt(const Recording &r, double fraction);

    void showContextMenu(const QPoint &pos);
    void showHeaderMenu(const QPoint &pos);
    void addTagToSelection();
    void showShortcuts();
    void showInFolder(const QString &path);
    void renameCurrentFile();
    void renameSelectionToTitles();
    void renameCurrentTo(const QString &newBase);
    void undoRename();
    void deleteSelection();
    void deleteRecordings(const QList<Recording> &recs);
    void deletePermanently(const QList<Recording> &recs);
    void removeFromView(const QSet<QString> &paths, int oldRow);
    void undoTrash();
    QList<Recording> selectedRecordings() const;
    bool renameOnDisk(int row, const QString &newPath, QString *error);

    const Recording *currentRecording() const;
    QStringList selectedFingerprints() const;
    QStringList allTags() const;
    void applyToSelection(const std::function<void(Recording &)> &fn);
    void setArchived(const QList<Recording> &recs, bool archived, bool offerUndo = true);
    void toggleArchiveSelection();

    Database m_db;
    RecordingModel *m_model;
    FilterProxy *m_proxy;
    RecordingTable *m_table;
    DetailPanel *m_detail;
    PlayerBar *m_player;
    WaveformAnalyzer *m_analyzer;
    NoticeBar *m_notice;
    struct Trashed { Recording rec; QString trashPath; };
    QList<Trashed> m_lastTrashed;
    QList<QPair<QString, QString>> m_lastRenames; // (current path, original path)
    QStringList m_lastArchived; // fingerprints changed by the last archive/unarchive
    bool m_lastArchivedTo = false;

    QAction *m_openAction = nullptr;
    QAction *m_rescanAction = nullptr;
    QAction *m_helpAction = nullptr;
    QAction *m_searchIcon = nullptr;
    QToolButton *m_themeButton = nullptr;
    QList<QAction *> m_themeActions;
    QLabel *m_welcomeIcon = nullptr;

    QStackedWidget *m_stack;
    QSplitter *m_splitter;
    QListWidget *m_statusList;
    QListWidget *m_colorList;
    QListWidget *m_ratingList;
    QListWidget *m_tagList;
    QLineEdit *m_search;
    QLabel *m_countLabel;

    QFutureWatcher<ScanResult> m_scanWatcher;
    QHash<QString, QString> m_fpCache;
    QString m_root;
    bool m_rescanPending = false;
    bool m_suppressAutoplay = false;
    QFileSystemWatcher *m_fsWatcher;
    QTimer *m_rescanTimer;
    QTimer *m_sidebarTimer;
};

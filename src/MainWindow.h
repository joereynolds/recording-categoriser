#pragma once

#include "Database.h"
#include "Scanner.h"

#include <QFutureWatcher>
#include <QMainWindow>
#include <functional>

class DetailPanel;
class DurationProber;
class FilterProxy;
class PlayerBar;
class QFileSystemWatcher;
class QLabel;
class QLineEdit;
class QListWidget;
class QSplitter;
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

private:
    QWidget *buildSidebar();
    QWidget *buildWelcome();
    void buildToolbar();
    void restoreSettings(const QString &initialDir);
    void saveSettings();

    void chooseFolder();
    void startScan();
    void onScanFinished();

    void onCurrentChanged();
    void onDetailEdited(const Recording &r);
    void onDurationFound(const QString &fp, qint64 ms);

    void scheduleSidebarRefresh();
    void refreshSidebar();
    void applyTagFilterFromList();
    void updateCountLabel();

    void togglePlay();
    void playCurrent();
    void playRecording(const Recording &r);

    void showContextMenu(const QPoint &pos);
    void showHeaderMenu(const QPoint &pos);
    void addTagToSelection();
    void showShortcuts();
    void showInFolder(const QString &path);

    const Recording *currentRecording() const;
    QStringList selectedFingerprints() const;
    QStringList allTags() const;
    void applyToSelection(const std::function<void(Recording &)> &fn);

    Database m_db;
    RecordingModel *m_model;
    FilterProxy *m_proxy;
    RecordingTable *m_table;
    DetailPanel *m_detail;
    PlayerBar *m_player;
    DurationProber *m_prober;

    QStackedWidget *m_stack;
    QSplitter *m_splitter;
    QListWidget *m_statusList;
    QListWidget *m_colorList;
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

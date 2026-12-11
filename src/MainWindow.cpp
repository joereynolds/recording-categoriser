#include "MainWindow.h"

#include "ChipDelegate.h"
#include "DetailPanel.h"
#include "DurationProber.h"
#include "FilterProxy.h"
#include "PlayerBar.h"
#include "RecordingModel.h"
#include "RecordingTable.h"

#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QCloseEvent>
#include <QDesktopServices>
#include <QDir>
#include <QFileDialog>
#include <QFileSystemWatcher>
#include <QHeaderView>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMap>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QSettings>
#include <QShortcut>
#include <QSplitter>
#include <QStackedWidget>
#include <QStandardPaths>
#include <QStatusBar>
#include <QTimer>
#include <QToolBar>
#include <QUrl>
#include <QVBoxLayout>
#include <QtConcurrent>

namespace {

QSettings settings()
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation);
    return QSettings(QDir(dir).filePath(QStringLiteral("settings.ini")), QSettings::IniFormat);
}

QLabel *sectionLabel(const QString &text)
{
    auto *l = new QLabel(text.toUpper());
    QFont f = l->font();
    f.setBold(true);
    f.setPointSizeF(f.pointSizeF() * 0.85);
    l->setFont(f);
    l->setEnabled(false);
    l->setContentsMargins(4, 8, 0, 2);
    return l;
}

QListWidget *sidebarList()
{
    auto *l = new QListWidget;
    l->setFrameShape(QFrame::NoFrame);
    l->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    l->setAttribute(Qt::WA_MacShowFocusRect, false);
    return l;
}

void fitListHeight(QListWidget *l)
{
    int h = 2 * l->frameWidth();
    for (int i = 0; i < l->count(); ++i)
        h += l->sizeHintForRow(i);
    l->setFixedHeight(h + 2);
}

} // namespace

MainWindow::MainWindow(const QString &initialDir, QWidget *parent) : QMainWindow(parent)
{
    QString error;
    if (!m_db.open(&error))
        QMessageBox::critical(this, tr("Database error"),
                              tr("Could not open the metadata database:\n%1\n\nChanges won't be saved.").arg(error));

    m_model = new RecordingModel(this);
    m_proxy = new FilterProxy(this);
    m_proxy->setSourceModel(m_model);
    m_proxy->setSortRole(RecordingModel::SortRole);
    m_proxy->setSortCaseSensitivity(Qt::CaseInsensitive);
    m_proxy->setDynamicSortFilter(true);

    // --- table ---
    m_table = new RecordingTable;
    m_table->setModel(m_proxy);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setSortingEnabled(true);
    m_table->setShowGrid(false);
    m_table->setWordWrap(false);
    m_table->setFrameShape(QFrame::NoFrame);
    m_table->setContextMenuPolicy(Qt::CustomContextMenu);
    m_table->verticalHeader()->hide();
    m_table->verticalHeader()->setDefaultSectionSize(m_table->fontMetrics().height() + 12);
    auto *chips = new ChipDelegate(m_table);
    m_table->setItemDelegateForColumn(RecordingModel::ColStatus, chips);
    m_table->setItemDelegateForColumn(RecordingModel::ColTags, chips);
    QHeaderView *header = m_table->horizontalHeader();
    header->setSectionsMovable(true);
    header->setHighlightSections(false);
    header->setStretchLastSection(true);
    header->setContextMenuPolicy(Qt::CustomContextMenu);
    const int em = m_table->fontMetrics().horizontalAdvance(QLatin1Char('M'));
    header->resizeSection(RecordingModel::ColTitle, em * 18);
    header->resizeSection(RecordingModel::ColStatus, em * 9);
    header->resizeSection(RecordingModel::ColTags, em * 16);
    header->resizeSection(RecordingModel::ColRating, em * 6);
    header->resizeSection(RecordingModel::ColLength, em * 4);
    header->resizeSection(RecordingModel::ColRecorded, em * 10);
    header->resizeSection(RecordingModel::ColKey, em * 7);
    header->resizeSection(RecordingModel::ColBpm, em * 3);
    m_table->sortByColumn(RecordingModel::ColRecorded, Qt::DescendingOrder);

    m_detail = new DetailPanel;
    m_player = new PlayerBar;
    m_prober = new DurationProber(this);

    // --- layout ---
    m_splitter = new QSplitter(Qt::Horizontal);
    m_splitter->addWidget(buildSidebar());
    m_splitter->addWidget(m_table);
    m_splitter->addWidget(m_detail);
    m_table->setMinimumWidth(200);
    m_splitter->setStretchFactor(0, 0);
    m_splitter->setStretchFactor(1, 1);
    m_splitter->setStretchFactor(2, 0);
    m_splitter->setCollapsible(1, false);
    m_splitter->setSizes({210, 820, 340});

    auto *main = new QWidget;
    auto *mainLayout = new QVBoxLayout(main);
    mainLayout->setContentsMargins(0, 0, 0, 0);
    mainLayout->setSpacing(0);
    mainLayout->addWidget(m_splitter, 1);
    auto *line = new QFrame;
    line->setFrameShape(QFrame::HLine);
    line->setFrameShadow(QFrame::Sunken);
    mainLayout->addWidget(line);
    mainLayout->addWidget(m_player);

    m_stack = new QStackedWidget;
    m_stack->addWidget(buildWelcome());
    m_stack->addWidget(main);
    setCentralWidget(m_stack);

    buildToolbar();
    m_countLabel = new QLabel;
    statusBar()->addPermanentWidget(m_countLabel);

    // --- timers & watchers ---
    m_fsWatcher = new QFileSystemWatcher(this);
    m_rescanTimer = new QTimer(this);
    m_rescanTimer->setSingleShot(true);
    m_rescanTimer->setInterval(2000);
    m_sidebarTimer = new QTimer(this);
    m_sidebarTimer->setSingleShot(true);
    m_sidebarTimer->setInterval(0);
    connect(m_fsWatcher, &QFileSystemWatcher::directoryChanged, m_rescanTimer, qOverload<>(&QTimer::start));
    connect(m_rescanTimer, &QTimer::timeout, this, &MainWindow::startScan);
    connect(m_sidebarTimer, &QTimer::timeout, this, &MainWindow::refreshSidebar);
    connect(&m_scanWatcher, &QFutureWatcher<ScanResult>::finished, this, &MainWindow::onScanFinished);

    // --- wiring ---
    connect(m_table->selectionModel(), &QItemSelectionModel::currentRowChanged, this, &MainWindow::onCurrentChanged);
    connect(m_table, &QTableView::doubleClicked, this, &MainWindow::playCurrent);
    connect(m_table, &RecordingTable::togglePlayRequested, this, &MainWindow::togglePlay);
    connect(m_table, &RecordingTable::playFromStartRequested, this, &MainWindow::playCurrent);
    connect(m_table, &RecordingTable::seekRequested, m_player, &PlayerBar::seekBy);
    connect(m_table, &RecordingTable::rateRequested, this, [this](int n) {
        applyToSelection([n](Recording &r) { r.rating = n; });
    });
    connect(m_table, &QWidget::customContextMenuRequested, this, &MainWindow::showContextMenu);
    connect(header, &QWidget::customContextMenuRequested, this, &MainWindow::showHeaderMenu);

    connect(m_detail, &DetailPanel::edited, this, &MainWindow::onDetailEdited);
    connect(m_detail, &DetailPanel::playRequested, this, &MainWindow::playCurrent);
    connect(m_detail, &DetailPanel::showInFolderRequested, this, &MainWindow::showInFolder);

    connect(m_player, &PlayerBar::togglePlayRequested, this, &MainWindow::togglePlay);
    connect(m_player, &PlayerBar::durationKnown, this, &MainWindow::onDurationFound);
    connect(m_player, &PlayerBar::errorMessage, this, [this](const QString &m) { statusBar()->showMessage(m, 6000); });
    connect(m_prober, &DurationProber::durationFound, this, &MainWindow::onDurationFound);

    for (auto sig : {&QAbstractItemModel::rowsInserted, &QAbstractItemModel::rowsRemoved})
        connect(m_proxy, sig, this, &MainWindow::updateCountLabel);
    connect(m_proxy, &QAbstractItemModel::modelReset, this, &MainWindow::updateCountLabel);
    connect(m_proxy, &QAbstractItemModel::layoutChanged, this, &MainWindow::updateCountLabel);

    // --- shortcuts that work anywhere in the window ---
    auto addShortcut = [this](const QKeySequence &seq, auto fn) {
        auto *s = new QShortcut(seq, this);
        connect(s, &QShortcut::activated, this, fn);
    };
    addShortcut(QKeySequence(Qt::Key_F2), [this] { m_detail->focusTitle(); });
    addShortcut(QKeySequence(Qt::CTRL | Qt::Key_T), [this] { m_detail->focusTagInput(); });
    addShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_T), [this] { addTagToSelection(); });
    addShortcut(QKeySequence(Qt::CTRL | Qt::Key_L), [this] { m_table->setFocus(); });
    addShortcut(QKeySequence(Qt::CTRL | Qt::Key_P), [this] { togglePlay(); });
    addShortcut(QKeySequence(Qt::Key_Escape), [this] {
        if (m_search->hasFocus() && !m_search->text().isEmpty())
            m_search->clear();
        m_table->setFocus();
    });

    resize(1400, 820);
    restoreSettings(initialDir);
}

QWidget *MainWindow::buildWelcome()
{
    auto *w = new QWidget;
    auto *v = new QVBoxLayout(w);
    v->addStretch(2);
    auto *title = new QLabel(tr("Music Idea Tagger"));
    QFont tf = title->font();
    tf.setPointSizeF(tf.pointSizeF() * 2.0);
    tf.setBold(true);
    title->setFont(tf);
    title->setAlignment(Qt::AlignCenter);
    v->addWidget(title);
    auto *text = new QLabel(
        tr("Point me at the folder your phone recordings land in.<br>"
           "I only <i>read</i> the audio files: titles, tags, notes and ratings are kept separately in<br>"
           "<code>%1</code>").arg(m_db.filePath().toHtmlEscaped()));
    text->setAlignment(Qt::AlignCenter);
    text->setTextFormat(Qt::RichText);
    text->setTextInteractionFlags(Qt::TextSelectableByMouse);
    v->addWidget(text);
    v->addSpacing(16);
    auto *button = new QPushButton(style()->standardIcon(QStyle::SP_DirOpenIcon), tr("Choose recordings folder…"));
    button->setMinimumHeight(40);
    connect(button, &QPushButton::clicked, this, &MainWindow::chooseFolder);
    auto *row = new QHBoxLayout;
    row->addStretch();
    row->addWidget(button);
    row->addStretch();
    v->addLayout(row);
    v->addStretch(3);
    return w;
}

QWidget *MainWindow::buildSidebar()
{
    auto *w = new QWidget;
    auto *v = new QVBoxLayout(w);
    v->setContentsMargins(6, 0, 0, 6);
    v->setSpacing(0);

    v->addWidget(sectionLabel(tr("Show")));
    m_statusList = sidebarList();
    auto addStatus = [this](const QIcon &icon, const QString &name, int value) {
        auto *item = new QListWidgetItem(icon, name, m_statusList);
        item->setData(Qt::UserRole, value);
        item->setData(Qt::UserRole + 1, name);
    };
    addStatus(QIcon(), tr("Active"), FilterProxy::StatusActive);
    addStatus(QIcon(), tr("Everything"), FilterProxy::StatusAll);
    for (int s = 0; s < Meta::StatusCount; ++s)
        addStatus(Meta::dotIcon(Meta::statusColor(s)), Meta::statusName(s), s);
    m_statusList->item(0)->setToolTip(tr("Everything except recordings marked Discard"));
    m_statusList->setCurrentRow(0);
    fitListHeight(m_statusList);
    v->addWidget(m_statusList);

    v->addWidget(sectionLabel(tr("Colour")));
    m_colorList = sidebarList();
    {
        auto *any = new QListWidgetItem(tr("Any colour"), m_colorList);
        any->setData(Qt::UserRole, FilterProxy::ColorAny);
        any->setData(Qt::UserRole + 1, any->text());
        for (int c = 0; c < Meta::ColorCount; ++c) {
            auto *item = new QListWidgetItem(Meta::colorIcon(c), c == 0 ? tr("No colour") : Meta::colorName(c), m_colorList);
            item->setData(Qt::UserRole, c);
            item->setData(Qt::UserRole + 1, item->text());
        }
    }
    m_colorList->setCurrentRow(0);
    fitListHeight(m_colorList);
    v->addWidget(m_colorList);

    auto *tagHeader = new QHBoxLayout;
    tagHeader->addWidget(sectionLabel(tr("Tags")));
    tagHeader->addStretch();
    auto *clearTags = new QPushButton(tr("clear"));
    clearTags->setFlat(true);
    clearTags->setCursor(Qt::PointingHandCursor);
    clearTags->setToolTip(tr("Untick all tag filters"));
    tagHeader->addWidget(clearTags);
    v->addLayout(tagHeader);
    m_tagList = sidebarList();
    m_tagList->setToolTip(tr("Tick tags to show only recordings that have all of them"));
    v->addWidget(m_tagList, 1);

    connect(m_statusList, &QListWidget::currentItemChanged, this, [this](QListWidgetItem *item) {
        if (item)
            m_proxy->setStatusFilter(item->data(Qt::UserRole).toInt());
    });
    connect(m_colorList, &QListWidget::currentItemChanged, this, [this](QListWidgetItem *item) {
        if (item)
            m_proxy->setColorFilter(item->data(Qt::UserRole).toInt());
    });
    connect(m_tagList, &QListWidget::itemChanged, this, &MainWindow::applyTagFilterFromList);
    connect(clearTags, &QPushButton::clicked, this, [this] {
        m_tagList->blockSignals(true);
        for (int i = 0; i < m_tagList->count(); ++i)
            m_tagList->item(i)->setCheckState(Qt::Unchecked);
        m_tagList->blockSignals(false);
        applyTagFilterFromList();
    });
    return w;
}

void MainWindow::buildToolbar()
{
    QToolBar *tb = addToolBar(tr("Main"));
    tb->setObjectName(QStringLiteral("mainToolbar"));
    tb->setMovable(false);
    tb->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);

    QAction *open = tb->addAction(style()->standardIcon(QStyle::SP_DirOpenIcon), tr("Open folder…"));
    open->setShortcut(QKeySequence::Open);
    open->setToolTip(tr("Choose the folder of recordings (Ctrl+O)"));
    connect(open, &QAction::triggered, this, &MainWindow::chooseFolder);

    QAction *rescan = tb->addAction(style()->standardIcon(QStyle::SP_BrowserReload), tr("Rescan"));
    rescan->setShortcut(QKeySequence::Refresh);
    rescan->setToolTip(tr("Look for new or changed recordings (F5)"));
    connect(rescan, &QAction::triggered, this, &MainWindow::startScan);

    auto *spacer = new QWidget;
    spacer->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    tb->addWidget(spacer);

    m_search = new QLineEdit;
    m_search->setPlaceholderText(tr("Search titles, tags, notes, keys…  (Ctrl+F)"));
    m_search->setClearButtonEnabled(true);
    m_search->setMinimumWidth(180);
    tb->addWidget(m_search);
    connect(m_search, &QLineEdit::textChanged, m_proxy, &FilterProxy::setSearchText);
    auto *find = new QShortcut(QKeySequence::Find, this);
    connect(find, &QShortcut::activated, this, [this] {
        m_search->setFocus();
        m_search->selectAll();
    });
    connect(m_search, &QLineEdit::returnPressed, this, [this] {
        m_table->setFocus();
        if (!m_table->currentIndex().isValid() && m_proxy->rowCount() > 0)
            m_table->setCurrentIndex(m_proxy->index(0, 0));
    });

    QAction *help = tb->addAction(style()->standardIcon(QStyle::SP_MessageBoxQuestion), tr("Shortcuts"));
    help->setShortcut(QKeySequence::HelpContents);
    connect(help, &QAction::triggered, this, &MainWindow::showShortcuts);
}

void MainWindow::restoreSettings(const QString &initialDir)
{
    QSettings s = settings();
    if (s.contains(QStringLiteral("window/geometry")))
        restoreGeometry(s.value(QStringLiteral("window/geometry")).toByteArray());
    if (s.contains(QStringLiteral("window/splitter")))
        m_splitter->restoreState(s.value(QStringLiteral("window/splitter")).toByteArray());
    if (s.contains(QStringLiteral("window/header"))) {
        QHeaderView *h = m_table->horizontalHeader();
        h->restoreState(s.value(QStringLiteral("window/header")).toByteArray());
        m_table->sortByColumn(h->sortIndicatorSection(), h->sortIndicatorOrder());
    }
    m_player->setVolume(s.value(QStringLiteral("player/volume"), 80).toInt());
    m_player->setAutoplay(s.value(QStringLiteral("player/autoplay"), false).toBool());

    QString root = initialDir;
    if (root.isEmpty())
        root = s.value(QStringLiteral("library/root")).toString();
    if (!root.isEmpty() && QFileInfo(root).isDir())
        setRoot(root);
}

void MainWindow::saveSettings()
{
    QSettings s = settings();
    s.setValue(QStringLiteral("window/geometry"), saveGeometry());
    s.setValue(QStringLiteral("window/splitter"), m_splitter->saveState());
    s.setValue(QStringLiteral("window/header"), m_table->horizontalHeader()->saveState());
    s.setValue(QStringLiteral("player/volume"), m_player->volume());
    s.setValue(QStringLiteral("player/autoplay"), m_player->autoplay());
    if (!m_root.isEmpty())
        s.setValue(QStringLiteral("library/root"), m_root);
}

void MainWindow::closeEvent(QCloseEvent *e)
{
    m_detail->flush();
    saveSettings();
    e->accept();
}

// ---------------------------------------------------------------- scanning

void MainWindow::chooseFolder()
{
    const QString start = m_root.isEmpty() ? QDir::homePath() : m_root;
    const QString dir = QFileDialog::getExistingDirectory(this, tr("Choose recordings folder"), start);
    if (!dir.isEmpty())
        setRoot(dir);
}

void MainWindow::setRoot(const QString &dir)
{
    const QString abs = QDir(dir).absolutePath();
    if (abs == m_root && m_model->rowCount() > 0) {
        startScan();
        return;
    }
    m_detail->flush();
    m_root = abs;
    setWindowTitle(QDir::toNativeSeparators(abs));
    { QSettings s = settings(); s.setValue(QStringLiteral("library/root"), m_root); }
    m_model->setRecordings({});
    m_stack->setCurrentIndex(1);
    startScan();
}

void MainWindow::startScan()
{
    if (m_root.isEmpty())
        return;
    if (m_scanWatcher.isRunning()) {
        m_rescanPending = true;
        return;
    }
    statusBar()->showMessage(tr("Scanning %1…").arg(QDir::toNativeSeparators(m_root)));
    const QString root = m_root;
    const QHash<QString, QString> cache = m_fpCache;
    m_scanWatcher.setFuture(QtConcurrent::run([root, cache] { return scanDirectory(root, cache); }));
}

void MainWindow::onScanFinished()
{
    ScanResult res = m_scanWatcher.result();
    if (res.root != m_root) { // folder changed while scanning
        m_rescanPending = false;
        startScan();
        return;
    }

    m_detail->flush();
    const Recording *cur = currentRecording();
    const QString keepFp = cur ? cur->fingerprint : QString();
    m_fpCache = res.cache;

    const QHash<QString, Recording> meta = m_db.loadAll();

    // If a file was edited (e.g. trimmed) its fingerprint changes; carry its
    // metadata over when the old fingerprint is gone but the path is the same.
    QSet<QString> scannedFps;
    for (const Recording &r : std::as_const(res.recordings))
        scannedFps.insert(r.fingerprint);
    QHash<QString, QString> orphanByPath;
    for (const Recording &m : meta)
        if (!scannedFps.contains(m.fingerprint) && !m.path.isEmpty() && m.hasMetadata())
            orphanByPath.insert(m.path, m.fingerprint);

    QList<DurationProber::Item> toProbe;
    QSet<QString> queued;
    for (Recording &r : res.recordings) {
        auto it = meta.constFind(r.fingerprint);
        if (it != meta.cend()) {
            r.copyMetadataFrom(*it);
            r.durationMs = it->durationMs;
        } else if (orphanByPath.contains(r.path)) {
            r.copyMetadataFrom(meta.value(orphanByPath.take(r.path)));
            m_db.save(r);
        }
        if (r.durationMs < 0 && !queued.contains(r.fingerprint)) {
            queued.insert(r.fingerprint);
            toProbe.append({r.fingerprint, r.path});
        }
    }
    const int found = int(res.recordings.size());

    m_suppressAutoplay = true;
    m_model->setRecordings(std::move(res.recordings));
    m_model->setPlaying(m_player->currentFingerprint());
    const int row = keepFp.isEmpty() ? -1 : m_model->rowOf(keepFp);
    if (row >= 0) {
        const QModelIndex pi = m_proxy->mapFromSource(m_model->index(row, 0));
        if (pi.isValid()) {
            m_table->setCurrentIndex(pi);
            m_table->scrollTo(pi);
        }
    }
    if (!m_table->currentIndex().isValid() && m_proxy->rowCount() > 0)
        m_table->setCurrentIndex(m_proxy->index(0, 0));
    if (!m_table->currentIndex().isValid())
        m_detail->setRecording(nullptr);
    m_suppressAutoplay = false;

    m_prober->clear();
    m_prober->enqueue(toProbe);

    if (!m_fsWatcher->directories().isEmpty())
        m_fsWatcher->removePaths(m_fsWatcher->directories());
    if (!res.dirs.isEmpty())
        m_fsWatcher->addPaths(res.dirs);

    refreshSidebar();
    updateCountLabel();
    statusBar()->showMessage(found == 0 ? tr("No audio files found in %1").arg(QDir::toNativeSeparators(m_root))
                                        : tr("Found %n recording(s)", nullptr, found),
                             5000);

    if (m_rescanPending) {
        m_rescanPending = false;
        startScan();
    }
}

// ---------------------------------------------------------------- selection & editing

const Recording *MainWindow::currentRecording() const
{
    const QModelIndex ci = m_table->currentIndex();
    if (!ci.isValid())
        return nullptr;
    const QModelIndex si = m_proxy->mapToSource(ci);
    return si.isValid() ? &m_model->at(si.row()) : nullptr;
}

QStringList MainWindow::selectedFingerprints() const
{
    QStringList fps;
    for (const QModelIndex &idx : m_table->selectionModel()->selectedRows())
        fps << idx.data(RecordingModel::FingerprintRole).toString();
    if (fps.isEmpty())
        if (const Recording *r = currentRecording())
            fps << r->fingerprint;
    fps.removeDuplicates();
    return fps;
}

QStringList MainWindow::allTags() const
{
    QSet<QString> tags;
    for (const Recording &r : m_model->recordings())
        for (const QString &t : r.tags)
            tags.insert(t);
    QStringList list(tags.cbegin(), tags.cend());
    list.sort();
    return list;
}

void MainWindow::onCurrentChanged()
{
    m_detail->flush(); // may change the model; re-read current afterwards
    const Recording *r = currentRecording();
    m_detail->setRecording(r);
    if (r && !m_suppressAutoplay && m_player->autoplay() && r->fingerprint != m_player->currentFingerprint())
        playRecording(*r);
}

void MainWindow::onDetailEdited(const Recording &r)
{
    if (!m_db.save(r))
        statusBar()->showMessage(tr("Couldn't save changes to %1").arg(m_db.filePath()), 8000);
    m_model->updateRecording(r);
    scheduleSidebarRefresh();
}

void MainWindow::applyToSelection(const std::function<void(Recording &)> &fn)
{
    const QStringList fps = selectedFingerprints();
    if (fps.isEmpty())
        return;
    m_detail->flush();
    for (const QString &fp : fps) {
        const int row = m_model->rowOf(fp);
        if (row < 0)
            continue;
        Recording r = m_model->at(row);
        fn(r);
        r.tags.removeDuplicates();
        r.tags.sort();
        if (!m_db.save(r))
            statusBar()->showMessage(tr("Couldn't save changes to %1").arg(m_db.filePath()), 8000);
        m_model->updateRecording(r);
    }
    m_detail->setRecording(currentRecording());
    scheduleSidebarRefresh();
    if (fps.size() > 1)
        statusBar()->showMessage(tr("Updated %1 recordings").arg(fps.size()), 3000);
}

void MainWindow::onDurationFound(const QString &fp, qint64 ms)
{
    if (m_prober->pending() == 0)
        updateCountLabel();
    const int row = m_model->rowOf(fp);
    if (row < 0)
        return;
    if (m_model->at(row).durationMs == ms)
        return;
    m_model->setDuration(fp, ms);
    m_db.saveDuration(fp, m_model->at(row).path, ms);
    m_detail->refreshFacts(m_model->at(row));
}

// ---------------------------------------------------------------- sidebar

void MainWindow::scheduleSidebarRefresh()
{
    m_sidebarTimer->start();
}

void MainWindow::refreshSidebar()
{
    int statusCounts[Meta::StatusCount] = {};
    int colorCounts[Meta::ColorCount] = {};
    int active = 0, untagged = 0;
    QMap<QString, int> tagCounts;
    const auto &all = m_model->recordings();
    for (const Recording &r : all) {
        if (r.status >= 0 && r.status < Meta::StatusCount)
            statusCounts[r.status]++;
        if (r.status != Meta::Discard)
            active++;
        if (r.color >= 0 && r.color < Meta::ColorCount)
            colorCounts[r.color]++;
        if (r.tags.isEmpty())
            untagged++;
        for (const QString &t : r.tags)
            tagCounts[t]++;
    }

    auto label = [](QListWidgetItem *item, int n) {
        item->setText(QStringLiteral("%1  (%2)").arg(item->data(Qt::UserRole + 1).toString()).arg(n));
    };
    for (int i = 0; i < m_statusList->count(); ++i) {
        QListWidgetItem *item = m_statusList->item(i);
        const int v = item->data(Qt::UserRole).toInt();
        label(item, v == FilterProxy::StatusActive ? active : v == FilterProxy::StatusAll ? int(all.size()) : statusCounts[v]);
    }
    for (int i = 0; i < m_colorList->count(); ++i) {
        QListWidgetItem *item = m_colorList->item(i);
        const int v = item->data(Qt::UserRole).toInt();
        label(item, v < 0 ? int(all.size()) : colorCounts[v]);
    }

    // Rebuild the tag list, keeping ticks.
    QSet<QString> checked;
    for (int i = 0; i < m_tagList->count(); ++i)
        if (m_tagList->item(i)->checkState() == Qt::Checked)
            checked.insert(m_tagList->item(i)->data(Qt::UserRole).toString());

    m_tagList->blockSignals(true);
    m_tagList->clear();
    auto addTag = [this, &checked](const QString &key, const QString &name, int count, const QIcon &icon) {
        auto *item = new QListWidgetItem(icon, QStringLiteral("%1  (%2)").arg(name).arg(count), m_tagList);
        item->setData(Qt::UserRole, key);
        item->setFlags(Qt::ItemIsEnabled | Qt::ItemIsUserCheckable);
        item->setCheckState(checked.contains(key) ? Qt::Checked : Qt::Unchecked);
        return item;
    };
    QListWidgetItem *u = addTag(FilterProxy::UntaggedToken, tr("(untagged)"), untagged, QIcon());
    QFont f = u->font();
    f.setItalic(true);
    u->setFont(f);
    for (auto it = tagCounts.cbegin(); it != tagCounts.cend(); ++it)
        addTag(it.key(), it.key(), it.value(), Meta::dotIcon(Meta::tagColor(it.key())));
    m_tagList->blockSignals(false);

    applyTagFilterFromList();
    m_detail->setKnownTags(tagCounts.keys());
}

void MainWindow::applyTagFilterFromList()
{
    QSet<QString> tags;
    for (int i = 0; i < m_tagList->count(); ++i)
        if (m_tagList->item(i)->checkState() == Qt::Checked)
            tags.insert(m_tagList->item(i)->data(Qt::UserRole).toString());
    m_proxy->setTagFilter(tags);
}

void MainWindow::updateCountLabel()
{
    QString text = tr("%1 of %2 shown").arg(m_proxy->rowCount()).arg(m_model->rowCount());
    if (m_prober->pending() > 0)
        text += tr("  ·  reading lengths…");
    m_countLabel->setText(text);
    m_countLabel->setToolTip(tr("Metadata: %1").arg(QDir::toNativeSeparators(m_db.filePath())));
}

// ---------------------------------------------------------------- playback

void MainWindow::playRecording(const Recording &r)
{
    m_player->play(r.path, r.displayTitle(), r.fingerprint);
    m_model->setPlaying(r.fingerprint);
}

void MainWindow::playCurrent()
{
    if (const Recording *r = currentRecording())
        playRecording(*r);
}

void MainWindow::togglePlay()
{
    // Playing: pause. Otherwise resume what's loaded if it's still selected,
    // else start the selected recording.
    if (m_player->isPlaying()) {
        m_player->togglePlay();
        return;
    }
    const Recording *r = currentRecording();
    if (r && r->fingerprint != m_player->currentFingerprint())
        playRecording(*r);
    else if (m_player->hasMedia())
        m_player->togglePlay();
    else if (r)
        playRecording(*r);
}

// ---------------------------------------------------------------- menus

void MainWindow::showContextMenu(const QPoint &pos)
{
    const QStringList fps = selectedFingerprints();
    if (fps.isEmpty())
        return;

    QMenu menu(this);
    menu.addAction(style()->standardIcon(QStyle::SP_MediaPlay), tr("Play"), this, &MainWindow::playCurrent);
    menu.addSeparator();

    QMenu *status = menu.addMenu(tr("Status"));
    for (int s = 0; s < Meta::StatusCount; ++s)
        status->addAction(Meta::dotIcon(Meta::statusColor(s)), Meta::statusName(s), this,
                          [this, s] { applyToSelection([s](Recording &r) { r.status = s; }); });

    QMenu *color = menu.addMenu(tr("Colour"));
    for (int c = 0; c < Meta::ColorCount; ++c)
        color->addAction(Meta::colorIcon(c), Meta::colorName(c), this,
                         [this, c] { applyToSelection([c](Recording &r) { r.color = c; }); });

    QMenu *rating = menu.addMenu(tr("Rating"));
    for (int n = 0; n <= 5; ++n)
        rating->addAction((n == 0 ? tr("No rating") : Meta::stars(n)) + QStringLiteral("\t%1").arg(n), this,
                          [this, n] { applyToSelection([n](Recording &r) { r.rating = n; }); });

    menu.addAction(tr("Add tag…"), QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_T), this, &MainWindow::addTagToSelection);

    QSet<QString> present;
    for (const QString &fp : fps) {
        const int row = m_model->rowOf(fp);
        if (row >= 0)
            for (const QString &t : m_model->at(row).tags)
                present.insert(t);
    }
    if (!present.isEmpty()) {
        QStringList sorted(present.cbegin(), present.cend());
        sorted.sort();
        QMenu *remove = menu.addMenu(tr("Remove tag"));
        for (const QString &t : sorted)
            remove->addAction(Meta::dotIcon(Meta::tagColor(t)), t, this,
                              [this, t] { applyToSelection([t](Recording &r) { r.tags.removeAll(t); }); });
    }

    if (fps.size() == 1) {
        if (const Recording *r = currentRecording()) {
            const QString path = r->path;
            menu.addSeparator();
            menu.addAction(style()->standardIcon(QStyle::SP_DirOpenIcon), tr("Show in folder"), this,
                           [this, path] { showInFolder(path); });
            menu.addAction(tr("Copy file path"), this, [path] { QApplication::clipboard()->setText(path); });
        }
    } else {
        menu.addSeparator();
        menu.addAction(tr("%1 recordings selected").arg(fps.size()))->setEnabled(false);
    }
    menu.exec(m_table->viewport()->mapToGlobal(pos));
}

void MainWindow::showHeaderMenu(const QPoint &pos)
{
    QHeaderView *h = m_table->horizontalHeader();
    QMenu menu(this);
    for (int c = 0; c < RecordingModel::ColCount; ++c) {
        QAction *a = menu.addAction(m_model->headerData(c, Qt::Horizontal, Qt::DisplayRole).toString());
        a->setCheckable(true);
        a->setChecked(!h->isSectionHidden(c));
        a->setEnabled(c != RecordingModel::ColTitle);
        connect(a, &QAction::toggled, h, [h, c](bool on) { h->setSectionHidden(c, !on); });
    }
    menu.exec(h->mapToGlobal(pos));
}

void MainWindow::addTagToSelection()
{
    const int n = int(selectedFingerprints().size());
    if (n == 0)
        return;
    QStringList choices = allTags();
    choices.prepend(QString());
    bool ok = false;
    const QString text = QInputDialog::getItem(
        this, tr("Add tag"),
        n == 1 ? tr("Tag (comma-separate for several):") : tr("Tag for %1 recordings (comma-separate for several):").arg(n),
        choices, 0, true, &ok);
    if (!ok)
        return;
    QStringList tags;
    for (const QString &part : text.split(',', Qt::SkipEmptyParts)) {
        const QString t = Meta::normaliseTag(part);
        if (!t.isEmpty())
            tags << t;
    }
    if (!tags.isEmpty())
        applyToSelection([tags](Recording &r) { r.tags << tags; });
}

void MainWindow::showInFolder(const QString &path)
{
    if (path.isEmpty())
        return;
    QDesktopServices::openUrl(QUrl::fromLocalFile(QFileInfo(path).absolutePath()));
}

void MainWindow::showShortcuts()
{
    QMessageBox box(this);
    box.setWindowTitle(tr("Shortcuts"));
    box.setTextFormat(Qt::RichText);
    box.setText(tr(
        "<table cellspacing=4>"
        "<tr><td><b>Space</b></td><td>Play / pause</td></tr>"
        "<tr><td><b>Enter</b>, double-click</td><td>Play selected from the start</td></tr>"
        "<tr><td><b>← / →</b></td><td>Seek back / forward 5 s</td></tr>"
        "<tr><td><b>0 – 5</b></td><td>Rate the selected recording(s)</td></tr>"
        "<tr><td><b>F2</b></td><td>Edit title</td></tr>"
        "<tr><td><b>Ctrl+T</b></td><td>Add a tag to the current recording</td></tr>"
        "<tr><td><b>Right-click</b></td><td>Bulk status / colour / rating / tags on the selection</td></tr>"
        "<tr><td><b>Ctrl+F</b></td><td>Search &nbsp; (<b>Enter</b> jumps to the list, <b>Esc</b> clears)</td></tr>"
        "<tr><td><b>Ctrl+L</b></td><td>Back to the list</td></tr>"
        "<tr><td><b>Ctrl+O</b> / <b>F5</b></td><td>Open folder / rescan</td></tr>"
        "</table><p>Metadata is stored in:<br><code>%1</code></p>")
                    .arg(QDir::toNativeSeparators(m_db.filePath()).toHtmlEscaped()));
    box.exec();
}

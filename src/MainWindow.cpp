#include "MainWindow.h"

#include "ChipDelegate.h"
#include "DetailPanel.h"
#include "FilterProxy.h"
#include "Icons.h"
#include "NoticeBar.h"
#include "PlayerBar.h"
#include "RatingDelegate.h"
#include "RecordingModel.h"
#include "RecordingTable.h"
#include "Settings.h"
#include "Waveform.h"
#include "WaveformAnalyzer.h"

#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QClipboard>
#include <QCloseEvent>
#include <QDesktopServices>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileDialog>
#include <QFileSystemWatcher>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMap>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QSettings>
#include <QScrollArea>
#include <QShortcut>
#include <QSplitter>
#include <QStackedWidget>
#include <QStandardPaths>
#include <QStatusBar>
#include <QStyleHints>
#include <QTimer>
#include <QToolBar>
#include <QToolButton>
#include <QUrl>
#include <QVBoxLayout>
#include <QtConcurrent>

namespace {

QLabel *sectionLabel(const QString &text)
{
    auto *l = new QLabel(text.toUpper());
    l->setObjectName(QStringLiteral("sectionLabel"));
    QFont f = l->font();
    f.setPointSizeF(f.pointSizeF() * 0.8);
    f.setLetterSpacing(QFont::AbsoluteSpacing, 0.8);
    l->setFont(f);
    return l;
}

// A free path in `dir` for `base`.`suffix`, adding " (2)", " (3)"… if taken.
QString uniquePath(const QDir &dir, const QString &base, const QString &suffix, const QString &except)
{
    QString candidate = dir.filePath(base + '.' + suffix);
    for (int n = 2; QFileInfo::exists(candidate) && candidate != except; ++n)
        candidate = dir.filePath(QStringLiteral("%1 (%2).%3").arg(base).arg(n).arg(suffix));
    return candidate;
}

QListWidget *sidebarList()
{
    auto *l = new QListWidget;
    l->setFrameShape(QFrame::NoFrame);
    l->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    l->setAttribute(Qt::WA_MacShowFocusRect, false);
    l->setIconSize(QSize(12, 12));
    return l;
}

void fitListHeight(QListWidget *l)
{
    l->ensurePolished(); // item padding comes from the stylesheet
    l->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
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
    m_table->verticalHeader()->setDefaultSectionSize(m_table->fontMetrics().height() + 20);
    m_table->setIconSize(QSize(12, 12));
    m_table->setItemDelegateForColumn(RecordingModel::ColWaveform, new WaveformDelegate(m_table));
    m_table->setRatingDelegate(new RatingDelegate(m_table));
    auto *chips = new ChipDelegate(m_table);
    m_table->setItemDelegateForColumn(RecordingModel::ColStatus, chips);
    m_table->setItemDelegateForColumn(RecordingModel::ColTags, chips);
    QHeaderView *header = m_table->horizontalHeader();
    header->setSectionsMovable(true);
    header->setHighlightSections(false);
    header->setStretchLastSection(true);
    header->setContextMenuPolicy(Qt::CustomContextMenu);
    const int em = m_table->fontMetrics().horizontalAdvance(QLatin1Char('M'));
    header->resizeSection(RecordingModel::ColTitle, em * 17);
    header->resizeSection(RecordingModel::ColWaveform, em * 13);
    header->resizeSection(RecordingModel::ColStatus, em * 9);
    header->resizeSection(RecordingModel::ColTags, em * 16);
    header->resizeSection(RecordingModel::ColRating, RatingDelegate::widthNeeded(m_table->fontMetrics()) + 4);
    header->resizeSection(RecordingModel::ColLength, em * 5);
    header->resizeSection(RecordingModel::ColRecorded, em * 10);
    header->resizeSection(RecordingModel::ColKey, em * 7);
    header->resizeSection(RecordingModel::ColBpm, em * 3);
    m_table->sortByColumn(RecordingModel::ColRecorded, Qt::DescendingOrder);

    m_detail = new DetailPanel;
    m_player = new PlayerBar;
    m_analyzer = new WaveformAnalyzer(this);

    // --- layout ---
    m_splitter = new QSplitter(Qt::Horizontal);
    m_splitter->setHandleWidth(1);
    {
        // Scrolls when the window is too short for every filter section.
        auto *scroll = new QScrollArea;
        scroll->setObjectName(QStringLiteral("sidebarScroll"));
        scroll->setFrameShape(QFrame::NoFrame);
        scroll->setWidgetResizable(true);
        scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        QWidget *sidebar = buildSidebar();
        scroll->setWidget(sidebar);
        scroll->setMinimumWidth(sidebar->minimumWidth());
        m_splitter->addWidget(scroll);
    }
    m_notice = new NoticeBar;
    connect(m_notice, &NoticeBar::closed, this, [this] {
        QWidget *f = QApplication::focusWidget();
        if (!f || f == m_notice || m_notice->isAncestorOf(f) || !f->isVisible())
            m_table->setFocus(); // back to the list after a prompt
    });
    auto *listPane = new QWidget;
    auto *listLayout = new QVBoxLayout(listPane);
    listLayout->setContentsMargins(0, 0, 0, 0);
    listLayout->setSpacing(0);
    listLayout->addWidget(m_notice);
    listLayout->addWidget(m_table, 1);
    m_splitter->addWidget(listPane);
    m_splitter->addWidget(m_detail);
    m_table->setMinimumWidth(200);
    m_splitter->setStretchFactor(0, 0);
    m_splitter->setStretchFactor(1, 1);
    m_splitter->setStretchFactor(2, 0);
    m_splitter->setCollapsible(1, false);
    m_splitter->setSizes({220, 820, 360});

    auto *main = new QWidget;
    auto *mainLayout = new QVBoxLayout(main);
    mainLayout->setContentsMargins(0, 0, 0, 0);
    mainLayout->setSpacing(0);
    mainLayout->addWidget(m_splitter, 1);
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
    connect(m_table, &RecordingTable::waveformClicked, this, [this](const QModelIndex &idx, double f) {
        const QModelIndex si = m_proxy->mapToSource(idx);
        if (si.isValid())
            playAt(m_model->at(si.row()), f);
    });
    connect(m_table, &RecordingTable::ratingClicked, this, [this](const QModelIndex &idx, int stars) {
        const QModelIndex si = m_proxy->mapToSource(idx);
        if (!si.isValid())
            return;
        m_detail->flush();
        Recording r = m_model->at(si.row());
        r.rating = (stars == r.rating) ? 0 : stars; // clicking the current rating clears it
        if (!m_db.save(r))
            statusBar()->showMessage(tr("Couldn't save changes to %1").arg(m_db.filePath()), 8000);
        m_model->updateRecording(r);
        scheduleSidebarRefresh();
        const Recording *cur = currentRecording();
        if (cur && cur->fingerprint == r.fingerprint)
            m_detail->setRecording(cur);
    });
    connect(m_table, &RecordingTable::deleteClicked, this, [this](const QModelIndex &idx) {
        const QModelIndex si = m_proxy->mapToSource(idx);
        if (si.isValid())
            deleteRecordings({m_model->at(si.row())});
    });
    connect(m_table, &RecordingTable::rateRequested, this, [this](int n) {
        applyToSelection([n](Recording &r) { r.rating = n; });
    });
    connect(m_table, &QWidget::customContextMenuRequested, this, &MainWindow::showContextMenu);
    connect(header, &QWidget::customContextMenuRequested, this, &MainWindow::showHeaderMenu);

    connect(m_detail, &DetailPanel::edited, this, &MainWindow::onDetailEdited);
    connect(m_detail, &DetailPanel::playRequested, this, &MainWindow::playCurrent);
    connect(m_detail, &DetailPanel::showInFolderRequested, this, &MainWindow::showInFolder);
    connect(m_detail, &DetailPanel::renameFileRequested, this, &MainWindow::renameCurrentTo);
    connect(m_detail, &DetailPanel::deleteRequested, this, &MainWindow::deleteSelection);
    connect(m_detail, &DetailPanel::archiveRequested, this, &MainWindow::toggleArchiveSelection);
    connect(m_table, &RecordingTable::archiveRequested, this, &MainWindow::toggleArchiveSelection);
    connect(m_table, &RecordingTable::archiveClicked, this, [this](const QModelIndex &idx) {
        const QModelIndex si = m_proxy->mapToSource(idx);
        if (si.isValid()) {
            const Recording r = m_model->at(si.row());
            setArchived({r}, !r.archived);
        }
    });
    connect(m_detail, &DetailPanel::seekRequested, this, [this](double f) {
        if (const Recording *r = currentRecording())
            playAt(*r, f);
    });

    connect(m_player, &PlayerBar::togglePlayRequested, this, &MainWindow::togglePlay);
    connect(m_player, &PlayerBar::durationKnown, this, &MainWindow::onDurationFound);
    connect(m_player, &PlayerBar::errorMessage, this, [this](const QString &m) { statusBar()->showMessage(m, 6000); });
    connect(m_player, &PlayerBar::progressChanged, this, [this](const QString &fp, double p) {
        m_model->setPlaybackProgress(p);
        m_detail->setPlaybackProgress(fp, p);
    });
    connect(m_analyzer, &WaveformAnalyzer::analysed, this, &MainWindow::onAnalysed);
    connect(QGuiApplication::styleHints(), &QStyleHints::colorSchemeChanged, this, [this] {
        if (Theme::mode() == Theme::System)
            setTheme(Theme::System);
    });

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
    addShortcut(QKeySequence(Qt::SHIFT | Qt::Key_F2), [this] { renameCurrentFile(); });
    {
        auto *del = new QShortcut(QKeySequence::Delete, m_table);
        del->setContext(Qt::WidgetShortcut);
        connect(del, &QShortcut::activated, this, &MainWindow::deleteSelection);
    }
    addShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_D),
                [this] { setTheme(Theme::isDark() ? Theme::Light : Theme::Dark); });
    addShortcut(QKeySequence(Qt::CTRL | Qt::Key_L), [this] { m_table->setFocus(); });
    addShortcut(QKeySequence(Qt::CTRL | Qt::Key_P), [this] { togglePlay(); });
    addShortcut(QKeySequence(Qt::Key_Escape), [this] {
        if (m_search->hasFocus() && !m_search->text().isEmpty())
            m_search->clear();
        m_table->setFocus();
    });

    resize(1440, 860);
    refreshIcons();
    restoreSettings(initialDir);
}

QWidget *MainWindow::buildWelcome()
{
    auto *w = new QWidget;
    auto *v = new QVBoxLayout(w);
    v->addStretch(2);
    m_welcomeIcon = new QLabel;
    m_welcomeIcon->setAlignment(Qt::AlignCenter);
    v->addWidget(m_welcomeIcon);
    v->addSpacing(8);
    auto *title = new QLabel(tr("Music Idea Tagger"));
    title->setObjectName(QStringLiteral("welcomeTitle"));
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
    text->setObjectName(QStringLiteral("muted"));
    v->addWidget(text);
    v->addSpacing(20);
    auto *button = new QPushButton(tr("Choose recordings folder…"));
    button->setObjectName(QStringLiteral("primaryButton"));
    button->setCursor(Qt::PointingHandCursor);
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
    w->setObjectName(QStringLiteral("sidebar"));
    w->setAttribute(Qt::WA_StyledBackground);
    w->setMinimumWidth(170);
    auto *v = new QVBoxLayout(w);
    v->setContentsMargins(0, 0, 0, 8);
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
    addStatus(QIcon(), tr("Archived"), FilterProxy::StatusArchived);
    m_statusList->item(1)->setToolTip(tr("Everything that isn't archived"));
    m_statusList->item(m_statusList->count() - 1)->setToolTip(tr("Recordings you've archived: hidden everywhere else"));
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

    v->addWidget(sectionLabel(tr("Rating")));
    m_ratingList = sidebarList();
    {
        const int starPx = fontMetrics().height() - 2;
        m_ratingList->setIconSize(QSize(5 * starPx, starPx));
        auto addRating = [this, starPx](int value, const QString &name) {
            QIcon icon;
            if (value > 0)
                icon = QIcon(RatingDelegate::starsPixmap(value, starPx, devicePixelRatioF()));
            auto *item = new QListWidgetItem(icon, name, m_ratingList);
            item->setData(Qt::UserRole, value);
            item->setData(Qt::UserRole + 1, name);
            if (value > 0)
                item->setToolTip(value == 1 ? tr("Rated 1 star") : tr("Rated %1 stars").arg(value));
            return item;
        };
        addRating(FilterProxy::RatingAny, tr("Any rating"));
        for (int stars = 5; stars >= 1; --stars)
            addRating(stars, QString());
        addRating(0, tr("Unrated"));
    }
    m_ratingList->setCurrentRow(0);
    fitListHeight(m_ratingList);
    v->addWidget(m_ratingList);

    auto *tagHeader = new QHBoxLayout;
    tagHeader->addWidget(sectionLabel(tr("Tags")));
    tagHeader->addStretch();
    auto *clearTags = new QPushButton(tr("clear"));
    clearTags->setObjectName(QStringLiteral("linkButton"));
    clearTags->setCursor(Qt::PointingHandCursor);
    clearTags->setToolTip(tr("Untick all tag filters"));
    tagHeader->addWidget(clearTags);
    v->addLayout(tagHeader);
    m_tagList = sidebarList();
    m_tagList->setToolTip(tr("Tick tags to show only recordings that have all of them"));
    v->addWidget(m_tagList, 1);

    connect(m_statusList, &QListWidget::currentItemChanged, this, [this](QListWidgetItem *item) {
        if (!item)
            return;
        m_proxy->setStatusFilter(item->data(Qt::UserRole).toInt());
        scheduleSidebarRefresh(); // other sections count the archived set when it's shown
    });
    connect(m_colorList, &QListWidget::currentItemChanged, this, [this](QListWidgetItem *item) {
        if (item)
            m_proxy->setColorFilter(item->data(Qt::UserRole).toInt());
    });
    connect(m_ratingList, &QListWidget::currentItemChanged, this, [this](QListWidgetItem *item) {
        if (item)
            m_proxy->setRatingFilter(item->data(Qt::UserRole).toInt());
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
    tb->setIconSize(QSize(18, 18));

    QAction *open = m_openAction = tb->addAction(tr("Open folder…"));
    open->setShortcut(QKeySequence::Open);
    open->setToolTip(tr("Choose the folder of recordings (Ctrl+O)"));
    connect(open, &QAction::triggered, this, &MainWindow::chooseFolder);

    QAction *rescan = m_rescanAction = tb->addAction(tr("Rescan"));
    rescan->setShortcut(QKeySequence::Refresh);
    rescan->setToolTip(tr("Look for new or changed recordings (F5)"));
    connect(rescan, &QAction::triggered, this, &MainWindow::startScan);

    auto *spacer = new QWidget;
    spacer->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    tb->addWidget(spacer);

    m_search = new QLineEdit;
    m_search->setObjectName(QStringLiteral("search"));
    m_searchIcon = m_search->addAction(QIcon(), QLineEdit::LeadingPosition);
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

    tb->addSeparator();
    m_themeButton = new QToolButton;
    m_themeButton->setToolTip(tr("Appearance (Ctrl+Shift+D toggles light/dark)"));
    m_themeButton->setPopupMode(QToolButton::InstantPopup);
    auto *themeMenu = new QMenu(m_themeButton);
    auto *themeGroup = new QActionGroup(themeMenu);
    const QList<QPair<QString, Theme::Mode>> modes = {
        {tr("Match system"), Theme::System}, {tr("Light"), Theme::Light}, {tr("Dark"), Theme::Dark}};
    for (const auto &[name, mode] : modes) {
        QAction *a = themeMenu->addAction(name);
        a->setCheckable(true);
        a->setData(int(mode));
        themeGroup->addAction(a);
        m_themeActions << a;
        connect(a, &QAction::triggered, this, [this, mode] { setTheme(mode); });
    }
    m_themeButton->setMenu(themeMenu);
    tb->addWidget(m_themeButton);

    QAction *help = m_helpAction = tb->addAction(tr("Shortcuts"));
    help->setToolTip(tr("Keyboard shortcuts (F1)"));
    help->setShortcut(QKeySequence::HelpContents);
    connect(help, &QAction::triggered, this, &MainWindow::showShortcuts);
    if (auto *b = qobject_cast<QToolButton *>(tb->widgetForAction(help)))
        b->setToolButtonStyle(Qt::ToolButtonIconOnly);
    if (auto *b = qobject_cast<QToolButton *>(tb->widgetForAction(rescan)))
        b->setToolButtonStyle(Qt::ToolButtonIconOnly);
}

void MainWindow::refreshIcons()
{
    const QColor fg = palette().color(QPalette::ButtonText);
    if (m_openAction) {
        m_openAction->setIcon(Icons::icon(Icons::Folder, fg));
        m_rescanAction->setIcon(Icons::icon(Icons::Refresh, fg));
        m_helpAction->setIcon(Icons::icon(Icons::Help, fg));
        m_searchIcon->setIcon(Icons::icon(Icons::Search, palette().color(QPalette::PlaceholderText)));
        m_themeButton->setIcon(Icons::icon(Icons::Contrast, fg));
    }
    setWindowIcon(Icons::icon(Icons::Music, Theme::accent()));
    if (m_welcomeIcon)
        m_welcomeIcon->setPixmap(Icons::icon(Icons::Music, Theme::accent()).pixmap(64, 64));
}

void MainWindow::changeEvent(QEvent *e)
{
    if (e->type() == QEvent::PaletteChange)
        refreshIcons();
    QMainWindow::changeEvent(e);
}

void MainWindow::setTheme(Theme::Mode mode)
{
    Theme::apply(mode);
    for (QAction *a : std::as_const(m_themeActions))
        a->setChecked(a->data().toInt() == int(mode));
    { QSettings s = appSettings(); s.setValue(QStringLiteral("ui/theme"), int(mode)); }
    refreshIcons();
    refreshSidebar(); // tag dot colours follow the theme
    m_table->viewport()->update();
}

void MainWindow::restoreSettings(const QString &initialDir)
{
    QSettings s = appSettings();
    if (s.contains(QStringLiteral("window/geometry")))
        restoreGeometry(s.value(QStringLiteral("window/geometry")).toByteArray());
    if (s.contains(QStringLiteral("window/splitter")))
        m_splitter->restoreState(s.value(QStringLiteral("window/splitter")).toByteArray());
    for (QAction *a : std::as_const(m_themeActions))
        a->setChecked(a->data().toInt() == int(Theme::mode()));
    if (s.contains(QStringLiteral("window/header2"))) {
        QHeaderView *h = m_table->horizontalHeader();
        h->restoreState(s.value(QStringLiteral("window/header2")).toByteArray());
        m_table->sortByColumn(h->sortIndicatorSection(), h->sortIndicatorOrder());
        // Older layouts made the Rating column too narrow for clickable stars.
        const int need = RatingDelegate::widthNeeded(m_table->fontMetrics()) + 4;
        if (h->sectionSize(RecordingModel::ColRating) < need)
            h->resizeSection(RecordingModel::ColRating, need);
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
    QSettings s = appSettings();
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
    { QSettings s = appSettings(); s.setValue(QStringLiteral("library/root"), m_root); }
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

    for (Recording &r : res.recordings) {
        auto it = meta.constFind(r.fingerprint);
        if (it != meta.cend()) {
            r.copyMetadataFrom(*it);
            r.durationMs = it->durationMs;
            r.waveform = it->waveform;
        } else if (orphanByPath.contains(r.path)) {
            r.copyMetadataFrom(meta.value(orphanByPath.take(r.path)));
            m_db.save(r);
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

    // Analyse waveforms in the order they're shown, so the top of the list fills in first.
    QList<WaveformAnalyzer::Item> toAnalyse;
    QSet<QString> queued;
    auto consider = [&](int srcRow) {
        const Recording &r = m_model->at(srcRow);
        if ((r.waveform.isEmpty() || r.durationMs < 0) && !queued.contains(r.fingerprint)) {
            queued.insert(r.fingerprint);
            toAnalyse.append({r.fingerprint, r.path});
        }
    };
    for (int i = 0; i < m_proxy->rowCount(); ++i)
        consider(m_proxy->mapToSource(m_proxy->index(i, 0)).row());
    for (int i = 0; i < m_model->rowCount(); ++i)
        consider(i);
    m_analyzer->clear();
    m_analyzer->enqueue(toAnalyse);

    if (!m_fsWatcher->directories().isEmpty())
        m_fsWatcher->removePaths(m_fsWatcher->directories());
    if (!res.dirs.isEmpty())
        m_fsWatcher->addPaths(res.dirs);

    refreshSidebar();
    updateCountLabel();
    statusBar()->showMessage(found == 0 ? tr("No audio files found in %1").arg(QDir::toNativeSeparators(m_root))
                                        : (found == 1 ? tr("Found 1 recording") : tr("Found %1 recordings").arg(found)),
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
    const int row = m_model->rowOf(fp);
    if (row < 0)
        return;
    if (m_model->at(row).durationMs == ms)
        return;
    m_model->setDuration(fp, ms);
    m_db.saveDuration(fp, m_model->at(row).path, ms);
    m_detail->refreshFacts(m_model->at(row));
}

void MainWindow::onAnalysed(const QString &fp, qint64 ms, const QByteArray &peaks)
{
    updateCountLabel();
    const int row = m_model->rowOf(fp);
    if (row < 0)
        return;
    const QByteArray waveform = peaks.isEmpty() ? QByteArray(1, '\0') : peaks; // 1 byte = undecodable
    if (ms <= 0)
        ms = qMax<qint64>(0, m_model->at(row).durationMs);
    m_model->setAnalysis(fp, ms, waveform);
    m_db.saveAnalysis(fp, m_model->at(row).path, ms, waveform);
    m_detail->refreshFacts(m_model->at(row));
    m_player->setWaveform(fp, waveform);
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
    int ratingCounts[6] = {};
    int active = 0, untagged = 0, archived = 0, notArchived = 0, shown = 0;
    QMap<QString, int> tagCounts;
    const auto &all = m_model->recordings();
    const bool inArchive = m_proxy->showingArchived();
    for (const Recording &r : all) {
        // "Show" counts are always for the normal (unarchived) list…
        if (r.archived) {
            ++archived;
        } else {
            ++notArchived;
            if (r.status >= 0 && r.status < Meta::StatusCount)
                statusCounts[r.status]++;
            if (r.status != Meta::Discard)
                active++;
        }
        // …the other sections count what the current view can show.
        if (r.archived != inArchive)
            continue;
        ++shown;
        if (r.color >= 0 && r.color < Meta::ColorCount)
            colorCounts[r.color]++;
        ratingCounts[qBound(0, r.rating, 5)]++;
        if (r.tags.isEmpty())
            untagged++;
        for (const QString &t : r.tags)
            tagCounts[t]++;
    }

    auto label = [](QListWidgetItem *item, int n) {
        const QString name = item->data(Qt::UserRole + 1).toString();
        item->setText(name.isEmpty() ? QStringLiteral("(%1)").arg(n) : QStringLiteral("%1  (%2)").arg(name).arg(n));
    };
    for (int i = 0; i < m_ratingList->count(); ++i) {
        QListWidgetItem *item = m_ratingList->item(i);
        const int v = item->data(Qt::UserRole).toInt();
        label(item, v < 0 ? shown : ratingCounts[v]);
    }
    for (int i = 0; i < m_statusList->count(); ++i) {
        QListWidgetItem *item = m_statusList->item(i);
        const int v = item->data(Qt::UserRole).toInt();
        label(item, v == FilterProxy::StatusArchived ? archived
                    : v == FilterProxy::StatusActive ? active
                    : v == FilterProxy::StatusAll    ? notArchived
                                                     : statusCounts[v]);
    }
    for (int i = 0; i < m_colorList->count(); ++i) {
        QListWidgetItem *item = m_colorList->item(i);
        const int v = item->data(Qt::UserRole).toInt();
        label(item, v < 0 ? shown : colorCounts[v]);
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
    fitListHeight(m_statusList);
    fitListHeight(m_colorList);
    fitListHeight(m_ratingList);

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
    if (const int n = m_analyzer->pending())
        text = tr("Drawing waveforms… %1 left").arg(n) + QStringLiteral("   ·   ") + text;
    m_countLabel->setText(text);
    m_countLabel->setToolTip(tr("Metadata: %1").arg(QDir::toNativeSeparators(m_db.filePath())));
}

// ---------------------------------------------------------------- playback

void MainWindow::playRecording(const Recording &r, double startFraction)
{
    m_player->play(r.path, r.displayTitle(), r.fingerprint, r.waveform, startFraction);
    m_model->setPlaying(r.fingerprint);
}

void MainWindow::playAt(const Recording &r, double fraction)
{
    if (r.fingerprint == m_player->currentFingerprint()) {
        m_player->seekToFraction(fraction);
        if (!m_player->isPlaying())
            m_player->togglePlay();
    } else {
        playRecording(r, fraction);
    }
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
    const QColor fg = palette().color(QPalette::Text);
    menu.addAction(Icons::icon(Icons::Play, fg), tr("Play"), this, &MainWindow::playCurrent);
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

    menu.addAction(tr("Add tags"), QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_T), this, &MainWindow::addTagToSelection);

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

    const QList<Recording> recs = selectedRecordings();
    menu.addSeparator();
    if (recs.size() == 1) {
        const QString path = recs.first().path;
        menu.addAction(Icons::icon(Icons::Folder, fg), tr("Show in folder"), this,
                       [this, path] { showInFolder(path); });
        menu.addAction(tr("Copy file path"), this, [path] { QApplication::clipboard()->setText(path); });
        menu.addAction(Icons::icon(Icons::Pencil, fg), tr("Rename file"), QKeySequence(Qt::SHIFT | Qt::Key_F2),
                       this, &MainWindow::renameCurrentFile);
    }
    int titled = 0;
    for (const Recording &r : recs)
        if (!Meta::safeFileBase(r.title).isEmpty() && Meta::safeFileBase(r.title) != QFileInfo(r.fileName).completeBaseName())
            ++titled;
    if (titled > 0)
        menu.addAction(recs.size() == 1 ? tr("Rename file to match title")
                                        : tr("Rename %1 files to match titles").arg(titled),
                       this, &MainWindow::renameSelectionToTitles);
    menu.addSeparator();
    {
        const bool unarchive = !recs.isEmpty() && recs.first().archived;
        const QString what = unarchive ? (recs.size() == 1 ? tr("Unarchive") : tr("Unarchive %1 recordings").arg(recs.size()))
                                       : (recs.size() == 1 ? tr("Archive") : tr("Archive %1 recordings").arg(recs.size()));
        menu.addAction(Icons::icon(Icons::Archive, fg), what, QKeySequence(Qt::Key_E), this,
                       &MainWindow::toggleArchiveSelection);
    }
    menu.addAction(Icons::icon(Icons::Trash, QColor(214, 96, 96)),
                   recs.size() == 1 ? tr("Move to Trash") : tr("Move %1 recordings to Trash").arg(recs.size()),
                   QKeySequence::Delete, this, &MainWindow::deleteSelection);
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
    const QStringList fps = selectedFingerprints();
    if (fps.isEmpty())
        return;
    m_detail->flush();
    const QString label = fps.size() == 1 ? tr("Add tags to “%1”:").arg(selectedRecordings().first().displayTitle())
                                          : tr("Add tags to %1 recordings:").arg(fps.size());
    m_notice->showPrompt(label, tr("tag, another tag…  (Enter to add, Esc to cancel)"), allTags(),
                         [this, fps](const QString &text) {
        QStringList tags;
        for (const QString &part : text.split(',', Qt::SkipEmptyParts)) {
            const QString t = Meta::normaliseTag(part);
            if (!t.isEmpty() && !tags.contains(t))
                tags << t;
        }
        if (tags.isEmpty())
            return;
        // Remember what each recording had, for Undo.
        QHash<QString, QStringList> before;
        int changed = 0;
        for (const QString &fp : fps) {
            const int row = m_model->rowOf(fp);
            if (row < 0)
                continue;
            Recording r = m_model->at(row);
            before.insert(fp, r.tags);
            const QStringList old = r.tags;
            r.tags << tags;
            r.tags.removeDuplicates();
            r.tags.sort();
            if (r.tags == old)
                continue;
            if (!m_db.save(r))
                statusBar()->showMessage(tr("Couldn't save changes to %1").arg(m_db.filePath()), 8000);
            m_model->updateRecording(r);
            ++changed;
        }
        m_detail->setRecording(currentRecording());
        scheduleSidebarRefresh();
        const QString what = tags.size() == 1 ? QStringLiteral("“%1”").arg(tags.first()) : tags.join(QStringLiteral(", "));
        if (changed == 0) {
            m_notice->showMessage(tr("Already tagged %1").arg(what), {}, 4000);
            return;
        }
        m_notice->showMessage(changed == 1 ? tr("Tagged %1").arg(what) : tr("Tagged %1 recordings %2").arg(changed).arg(what),
                              {{tr("Undo"), [this, before] {
                                    for (auto it = before.cbegin(); it != before.cend(); ++it) {
                                        const int row = m_model->rowOf(it.key());
                                        if (row < 0)
                                            continue;
                                        Recording r = m_model->at(row);
                                        r.tags = it.value();
                                        m_db.save(r);
                                        m_model->updateRecording(r);
                                    }
                                    m_detail->setRecording(currentRecording());
                                    scheduleSidebarRefresh();
                                }}},
                              10000);
    });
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
        "<tr><td><b>Click a waveform</b></td><td>Play from that point</td></tr>"
        "<tr><td><b>0 – 5</b></td><td>Rate the selected recording(s)</td></tr>"
        "<tr><td><b>F2</b></td><td>Edit title</td></tr>"
        "<tr><td><b>Ctrl+T</b></td><td>Add a tag to the current recording</td></tr>"
        "<tr><td><b>Right-click</b></td><td>Bulk status / colour / rating / tags on the selection</td></tr>"
        "<tr><td><b>Ctrl+F</b></td><td>Search &nbsp; (<b>Enter</b> jumps to the list, <b>Esc</b> clears)</td></tr>"
        "<tr><td><b>Shift+F2</b></td><td>Rename the file on disk</td></tr>"
        "<tr><td><b>E</b></td><td>Archive / unarchive the selection</td></tr>"
        "<tr><td><b>Delete</b></td><td>Move the selection to the Trash</td></tr>"
        "<tr><td><b>Ctrl+L</b></td><td>Back to the list</td></tr>"
        "<tr><td><b>Ctrl+O</b> / <b>F5</b></td><td>Open folder / rescan</td></tr>"
        "<tr><td><b>Ctrl+Shift+D</b></td><td>Toggle light / dark</td></tr>"
        "</table><p>Metadata is stored in:<br><code>%1</code></p>")
                    .arg(QDir::toNativeSeparators(m_db.filePath()).toHtmlEscaped()));
    box.exec();
}

// ---------------------------------------------------------------- file management

QList<Recording> MainWindow::selectedRecordings() const
{
    QList<Recording> out;
    QSet<int> seen;
    for (const QModelIndex &idx : m_table->selectionModel()->selectedRows()) {
        const int row = m_proxy->mapToSource(idx).row();
        if (row >= 0 && !seen.contains(row)) {
            seen.insert(row);
            out << m_model->at(row);
        }
    }
    if (out.isEmpty())
        if (const Recording *r = currentRecording())
            out << *r;
    return out;
}

bool MainWindow::renameOnDisk(int row, const QString &newPath, QString *error)
{
    if (row < 0) {
        if (error)
            *error = tr("not in the library");
        return false;
    }
    const Recording r = m_model->at(row);
    if (newPath == r.path)
        return true;
    QFile file(r.path);
    if (!file.rename(newPath)) {
        if (error)
            *error = file.errorString();
        return false;
    }
    m_model->setFilePath(row, newPath);
    m_db.updatePath(r.fingerprint, newPath);
    m_fpCache.clear(); // keyed by path; the next scan rebuilds it
    return true;
}

void MainWindow::renameCurrentFile()
{
    m_detail->focusFileName(); // renaming happens in place in the detail panel
}

void MainWindow::renameCurrentTo(const QString &newBase)
{
    const Recording *cur = currentRecording();
    if (!cur)
        return;
    m_detail->flush();
    const Recording r = *cur;
    const QFileInfo fi(r.path);
    const QString target = fi.dir().filePath(fi.suffix().isEmpty() ? newBase : newBase + '.' + fi.suffix());
    QString error;
    if (!renameOnDisk(m_model->rowOfPath(r.path), target, &error)) {
        m_detail->showRenameError(tr("Couldn't rename: %1").arg(error));
        return;
    }
    if (const Recording *now = currentRecording())
        m_detail->setRecording(now);
    m_lastRenames = {{target, r.path}};
    m_notice->showMessage(tr("Renamed to “%1”").arg(QFileInfo(target).fileName()),
                          {{tr("Undo"), [this] { undoRename(); }}}, 12000);
}

void MainWindow::renameSelectionToTitles()
{
    m_detail->flush();
    QList<QPair<QString, QString>> done; // (new path, old path)
    QStringList failed;
    QSet<QString> claimed;
    for (const Recording &r : selectedRecordings()) {
        const QString base = Meta::safeFileBase(r.title);
        const QFileInfo fi(r.path);
        if (base.isEmpty() || base == fi.completeBaseName())
            continue;
        QString to = uniquePath(fi.dir(), base, fi.suffix(), r.path);
        for (int n = 2; claimed.contains(to); ++n) // two selected recordings with the same title
            to = fi.dir().filePath(QStringLiteral("%1 (%2).%3").arg(base).arg(n).arg(fi.suffix()));
        claimed.insert(to);
        QString error;
        if (renameOnDisk(m_model->rowOfPath(r.path), to, &error))
            done.append({to, r.path});
        else
            failed << QStringLiteral("%1 (%2)").arg(r.fileName, error);
    }
    if (const Recording *now = currentRecording())
        m_detail->setRecording(now);
    m_lastRenames = done;

    QString text = done.size() == 1 ? tr("Renamed “%1” to “%2”").arg(QFileInfo(done.first().second).fileName(),
                                                                       QFileInfo(done.first().first).fileName())
                                    : tr("Renamed %1 files to match their titles").arg(done.size());
    if (!failed.isEmpty())
        text = (done.isEmpty() ? QString() : text + QStringLiteral(". "))
               + tr("Couldn't rename: %1").arg(failed.join(QStringLiteral(", ")));
    QList<NoticeBar::Action> actions;
    if (!done.isEmpty())
        actions.append({tr("Undo"), [this] { undoRename(); }});
    m_notice->showMessage(text, actions, failed.isEmpty() ? 12000 : 0, !failed.isEmpty());
}

void MainWindow::undoRename()
{
    QStringList failed;
    for (const auto &[now, before] : std::as_const(m_lastRenames)) {
        QString error;
        if (QFileInfo::exists(before) || !renameOnDisk(m_model->rowOfPath(now), before, &error))
            failed << QFileInfo(now).fileName();
    }
    m_lastRenames.clear();
    if (const Recording *cur = currentRecording())
        m_detail->setRecording(cur);
    if (!failed.isEmpty())
        m_notice->showMessage(tr("Couldn't undo the rename of: %1").arg(failed.join(QStringLiteral(", "))), {}, 0, true);
    else
        statusBar()->showMessage(tr("Rename undone"), 3000);
}

void MainWindow::deleteSelection()
{
    deleteRecordings(selectedRecordings());
}

// No confirmation popup: files go to the Trash and the notice bar offers Undo.
void MainWindow::deleteRecordings(const QList<Recording> &recs)
{
    if (recs.isEmpty())
        return;
    m_detail->flush();
    const int oldRow = m_table->currentIndex().row();

    QList<Trashed> trashed;
    QList<Recording> noTrash;
    QSet<QString> removed;
    for (const Recording &r : recs) {
        if (r.fingerprint == m_player->currentFingerprint())
            m_player->unload(); // don't keep playing a file that's gone
        QString inTrash;
        if (QFile::moveToTrash(r.path, &inTrash)) {
            trashed.append({r, inTrash});
            removed.insert(r.path);
        } else if (QFileInfo::exists(r.path)) {
            noTrash << r;
        } else {
            removed.insert(r.path); // already gone
        }
    }
    removeFromView(removed, oldRow);

    if (!noTrash.isEmpty()) {
        const QString what = noTrash.size() == 1 ? QStringLiteral("“%1”").arg(noTrash.first().fileName)
                                                 : tr("%1 files").arg(noTrash.size());
        m_notice->showMessage(tr("Couldn't move %1 to the Trash: this location doesn't have one. "
                                 "Delete permanently? This can't be undone.").arg(what),
                              {{tr("Delete permanently"), [this, noTrash] { deletePermanently(noTrash); }},
                               {tr("Keep"), {}}},
                              0, true);
        return;
    }
    if (trashed.isEmpty())
        return;
    m_lastTrashed = trashed;
    const QString text = trashed.size() == 1
                             ? tr("Moved “%1” to the Trash").arg(trashed.first().rec.displayTitle())
                             : tr("Moved %1 recordings to the Trash").arg(trashed.size());
    m_notice->showMessage(text, {{tr("Undo"), [this] { undoTrash(); }}}, 12000);
}

void MainWindow::deletePermanently(const QList<Recording> &recs)
{
    const int oldRow = m_table->currentIndex().row();
    QSet<QString> removed;
    QStringList failed;
    for (const Recording &r : recs) {
        if (r.fingerprint == m_player->currentFingerprint())
            m_player->unload();
        if (QFile::remove(r.path) || !QFileInfo::exists(r.path))
            removed.insert(r.path);
        else
            failed << r.fileName;
    }
    removeFromView(removed, oldRow);
    if (!failed.isEmpty())
        m_notice->showMessage(tr("Couldn't delete: %1").arg(failed.join(QStringLiteral(", "))), {}, 0, true);
    else
        statusBar()->showMessage(removed.size() == 1 ? tr("Deleted 1 file") : tr("Deleted %1 files").arg(removed.size()), 4000);
}

void MainWindow::removeFromView(const QSet<QString> &paths, int oldRow)
{
    if (paths.isEmpty())
        return;
    m_model->removePaths(paths);
    if (m_proxy->rowCount() > 0) { // land on the recording that took its place
        const int row = qBound(0, oldRow, m_proxy->rowCount() - 1);
        m_table->setCurrentIndex(m_proxy->index(row, 0));
    }
    if (!m_table->currentIndex().isValid())
        m_detail->setRecording(nullptr);
    refreshSidebar();
    updateCountLabel();
}

void MainWindow::undoTrash()
{
    QVector<Recording> restored;
    QStringList failed;
    for (const Trashed &t : std::as_const(m_lastTrashed)) {
        QDir().mkpath(QFileInfo(t.rec.path).absolutePath());
        if (QFileInfo::exists(t.rec.path) || !QFile::rename(t.trashPath, t.rec.path)) {
            failed << t.rec.fileName;
            continue;
        }
        // Freedesktop Trash keeps a .trashinfo record beside the file; tidy it up.
        const QFileInfo inTrash(t.trashPath);
        if (inTrash.dir().dirName() == QLatin1String("files"))
            QFile::remove(inTrash.dir().absoluteFilePath(QStringLiteral("../info/") + inTrash.fileName()
                                                         + QStringLiteral(".trashinfo")));
        restored << t.rec;
    }
    m_lastTrashed.clear();

    m_model->addRecordings(restored);
    if (!restored.isEmpty()) {
        const int row = m_model->rowOfPath(restored.first().path);
        const QModelIndex pi = m_proxy->mapFromSource(m_model->index(row, 0));
        if (pi.isValid()) {
            m_table->setCurrentIndex(pi);
            m_table->scrollTo(pi);
        }
    }
    refreshSidebar();
    updateCountLabel();
    if (!failed.isEmpty())
        m_notice->showMessage(tr("Couldn't restore: %1").arg(failed.join(QStringLiteral(", "))), {}, 0, true);
    else
        statusBar()->showMessage(restored.size() == 1 ? tr("Restored 1 recording") : tr("Restored %1 recordings").arg(restored.size()), 4000);
}

// ---------------------------------------------------------------- archive

void MainWindow::toggleArchiveSelection()
{
    const QList<Recording> recs = selectedRecordings();
    if (recs.isEmpty())
        return;
    // In the Archived view this brings things back; elsewhere it archives.
    setArchived(recs, !recs.first().archived);
}

void MainWindow::setArchived(const QList<Recording> &recs, bool archived, bool offerUndo)
{
    m_detail->flush();
    const int oldRow = m_table->currentIndex().row();
    const Recording *cur = currentRecording();
    const QString currentFp = cur ? cur->fingerprint : QString();
    QStringList changed;
    for (const Recording &rec : recs) {
        const int row = m_model->rowOf(rec.fingerprint);
        if (row < 0)
            continue;
        Recording r = m_model->at(row);
        if (r.archived == archived)
            continue;
        r.archived = archived;
        if (!m_db.save(r)) {
            statusBar()->showMessage(tr("Couldn't save changes to %1").arg(m_db.filePath()), 8000);
            continue;
        }
        m_model->updateRecording(r);
        changed << r.fingerprint;
    }
    if (changed.isEmpty())
        return;

    // The rows have left this view: land on whatever took their place.
    if (m_proxy->rowCount() > 0 && (changed.contains(currentFp) || !m_table->currentIndex().isValid()))
        m_table->setCurrentIndex(m_proxy->index(qBound(0, oldRow, m_proxy->rowCount() - 1), 0));
    m_detail->setRecording(currentRecording());
    scheduleSidebarRefresh();
    updateCountLabel();

    if (!offerUndo)
        return;
    m_lastArchived = changed;
    m_lastArchivedTo = archived;
    const QString name = changed.size() == 1 ? m_model->at(m_model->rowOf(changed.first())).displayTitle() : QString();
    const QString text = archived ? (changed.size() == 1 ? tr("Archived “%1”").arg(name)
                                                         : tr("Archived %1 recordings").arg(changed.size()))
                                  : (changed.size() == 1 ? tr("Unarchived “%1”").arg(name)
                                                         : tr("Unarchived %1 recordings").arg(changed.size()));
    m_notice->showMessage(text, {{tr("Undo"), [this] {
                              QList<Recording> back;
                              for (const QString &fp : std::as_const(m_lastArchived))
                                  if (const int row = m_model->rowOf(fp); row >= 0)
                                      back << m_model->at(row);
                              setArchived(back, !m_lastArchivedTo, false);
                              m_lastArchived.clear();
                          }}},
                          10000);
}

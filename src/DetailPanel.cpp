#include "DetailPanel.h"

#include "FlowLayout.h"
#include "Icons.h"
#include "Waveform.h"
#include "StarRating.h"

#include <QComboBox>
#include <QCompleter>
#include <QDir>
#include <QEvent>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QStringListModel>
#include <QStyle>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

DetailPanel::DetailPanel(QWidget *parent) : QWidget(parent)
{
    setObjectName(QStringLiteral("detailPanel"));
    setAttribute(Qt::WA_StyledBackground);
    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(14, 14, 14, 14);

    m_empty = new QLabel(tr("Select a recording to see and edit its details."));
    m_empty->setAlignment(Qt::AlignCenter);
    m_empty->setWordWrap(true);
    outer->addWidget(m_empty, 1);

    m_form = new QWidget;
    auto *v = new QVBoxLayout(m_form);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(10);

    m_title = new QLineEdit;
    m_title->setObjectName(QStringLiteral("titleEdit"));
    QFont tf = m_title->font();
    tf.setPointSizeF(tf.pointSizeF() * 1.35);
    tf.setBold(true);
    m_title->setFont(tf);
    m_title->setToolTip(tr("Your name for this recording (F2). Leave blank to use the file name."));
    v->addWidget(m_title);

    m_fileInfo = new QLabel;
    m_fileInfo->setWordWrap(true);
    m_fileInfo->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_fileInfo->setTextFormat(Qt::RichText);
    m_fileInfo->setObjectName(QStringLiteral("fileInfo"));
    m_fileInfo->setContentsMargins(7, 0, 0, 0);
    v->addWidget(m_fileInfo);

    m_wave = new WaveformSeek;
    m_wave->setFixedHeight(56);
    m_wave->setToolTip(tr("Click to play from here"));
    v->addWidget(m_wave);
    connect(m_wave, &WaveformSeek::seekRequested, this, &DetailPanel::seekRequested);

    auto *buttons = new QHBoxLayout;
    m_playButton = new QPushButton(tr("Play"));
    m_revealButton = new QPushButton(tr("Show in folder"));
    m_renameButton = new QPushButton(tr("Rename file…"));
    m_renameButton->setToolTip(tr("Rename the file on disk (Shift+F2). Tags and notes are kept."));
    m_deleteButton = new QPushButton;
    m_deleteButton->setToolTip(tr("Move to Trash (Del)"));
    m_deleteButton->setAccessibleName(tr("Move to Trash"));
    for (QPushButton *b : {m_playButton, m_revealButton, m_renameButton}) {
        b->setObjectName(QStringLiteral("pill"));
        b->setCursor(Qt::PointingHandCursor);
        buttons->addWidget(b);
    }
    buttons->addStretch();
    m_deleteButton->setObjectName(QStringLiteral("pill"));
    m_deleteButton->setCursor(Qt::PointingHandCursor);
    buttons->addWidget(m_deleteButton);
    connect(m_renameButton, &QPushButton::clicked, this, &DetailPanel::renameRequested);
    connect(m_deleteButton, &QPushButton::clicked, this, &DetailPanel::deleteRequested);
    v->addLayout(buttons);
    v->addSpacing(4);
    connect(m_playButton, &QPushButton::clicked, this, &DetailPanel::playRequested);
    connect(m_revealButton, &QPushButton::clicked, this, [this] { emit showInFolderRequested(m_rec.path); });

    auto *form = new QFormLayout;
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    form->setHorizontalSpacing(14);
    form->setVerticalSpacing(10);
    form->setLabelAlignment(Qt::AlignLeft | Qt::AlignVCenter);

    m_status = new QComboBox;
    for (int s = 0; s < Meta::StatusCount; ++s)
        m_status->addItem(Meta::dotIcon(Meta::statusColor(s)), Meta::statusName(s));
    form->addRow(tr("Status"), m_status);

    m_rating = new StarRating;
    form->addRow(tr("Rating"), m_rating);

    m_color = new QComboBox;
    for (int c = 0; c < Meta::ColorCount; ++c)
        m_color->addItem(Meta::colorIcon(c), Meta::colorName(c));
    form->addRow(tr("Colour"), m_color);

    auto *tagBox = new QWidget;
    auto *tagLayout = new QVBoxLayout(tagBox);
    tagLayout->setContentsMargins(0, 0, 0, 0);
    m_tagChips = new QWidget;
    m_tagFlow = new FlowLayout(m_tagChips, 4);
    m_tagInput = new QLineEdit;
    m_tagInput->setObjectName(QStringLiteral("tagInput"));
    m_tagInput->setPlaceholderText(tr("Add tag… (Enter; commas for several)"));
    m_tagModel = new QStringListModel(this);
    auto *completer = new QCompleter(m_tagModel, this);
    completer->setCaseSensitivity(Qt::CaseInsensitive);
    completer->setFilterMode(Qt::MatchContains);
    m_tagInput->setCompleter(completer);
    tagLayout->addWidget(m_tagChips);
    tagLayout->addWidget(m_tagInput);
    form->addRow(tr("Tags"), tagBox);

    m_key = new QComboBox;
    m_key->addItem(QStringLiteral("—"), QString());
    for (const QString &k : Meta::musicalKeys())
        m_key->addItem(k, k);
    m_key->setMaxVisibleItems(25);
    form->addRow(tr("Key"), m_key);

    m_bpm = new QSpinBox;
    m_bpm->setRange(0, 400);
    m_bpm->setSpecialValueText(QStringLiteral("—"));
    m_bpm->setKeyboardTracking(false);
    form->addRow(tr("BPM"), m_bpm);

    v->addLayout(form);

    v->addSpacing(4);
    v->addWidget(new QLabel(tr("Notes")));
    m_notes = new QPlainTextEdit;
    m_notes->setPlaceholderText(tr("Lyrics, chords, tuning, what this idea could be for…"));
    v->addWidget(m_notes, 1);

    outer->addWidget(m_form, 1);

    m_notesTimer = new QTimer(this);
    m_notesTimer->setSingleShot(true);
    m_notesTimer->setInterval(700);

    // --- wiring ---
    connect(m_title, &QLineEdit::editingFinished, this, [this] { flush(); });
    connect(m_status, &QComboBox::currentIndexChanged, this, [this](int i) {
        if (m_loading) return;
        m_rec.status = i;
        commit();
    });
    connect(m_rating, &StarRating::ratingChanged, this, [this](int r) {
        if (m_loading) return;
        m_rec.rating = r;
        commit();
    });
    connect(m_color, &QComboBox::currentIndexChanged, this, [this](int i) {
        if (m_loading) return;
        m_rec.color = i;
        commit();
    });
    connect(m_key, &QComboBox::currentIndexChanged, this, [this](int) {
        if (m_loading) return;
        m_rec.musicalKey = m_key->currentData().toString();
        commit();
    });
    connect(m_bpm, &QSpinBox::valueChanged, this, [this](int v) {
        if (m_loading) return;
        m_rec.bpm = v;
        commit();
    });
    connect(m_notes, &QPlainTextEdit::textChanged, this, [this] {
        if (m_loading) return;
        m_notesDirty = true;
        m_notesTimer->start();
    });
    connect(m_notesTimer, &QTimer::timeout, this, &DetailPanel::commitNotes);
    connect(m_tagInput, &QLineEdit::returnPressed, this, [this] { addTagsFromText(m_tagInput->text()); });
    connect(completer, qOverload<const QString &>(&QCompleter::activated), this,
            [this](const QString &) { addTagsFromText(m_tagInput->text()); }, Qt::QueuedConnection);

    refreshIcons();
    setRecording(nullptr);
}

void DetailPanel::changeEvent(QEvent *e)
{
    if (e->type() == QEvent::PaletteChange) {
        refreshIcons();
        if (m_has)
            rebuildTagChips(); // tag colours depend on the theme
    }
    QWidget::changeEvent(e);
}

void DetailPanel::refreshIcons()
{
    const QColor fg = palette().color(QPalette::ButtonText);
    m_playButton->setIcon(Icons::icon(Icons::Play, fg));
    m_revealButton->setIcon(Icons::icon(Icons::Folder, fg));
    m_renameButton->setIcon(Icons::icon(Icons::Pencil, fg));
    m_deleteButton->setIcon(Icons::icon(Icons::Trash, QColor(214, 96, 96)));
}

void DetailPanel::setPlaybackProgress(const QString &fingerprint, double progress)
{
    if (m_has)
        m_wave->setProgress(fingerprint == m_rec.fingerprint ? progress : -1);
}

void DetailPanel::commit()
{
    if (!m_has || m_loading)
        return;
    emit edited(m_rec);
}

void DetailPanel::commitNotes()
{
    if (!m_has || !m_notesDirty)
        return;
    m_notesDirty = false;
    m_rec.notes = m_notes->toPlainText();
    commit();
}

void DetailPanel::flush()
{
    if (!m_has)
        return;
    m_notesTimer->stop();
    bool changed = false;
    const QString title = m_title->text().trimmed();
    if (title != m_rec.title) {
        m_rec.title = title;
        changed = true;
    }
    if (m_notesDirty) {
        m_notesDirty = false;
        m_rec.notes = m_notes->toPlainText();
        changed = true;
    }
    if (changed)
        commit();
}

void DetailPanel::setRecording(const Recording *r)
{
    flush();
    const bool sameRecording = r && m_has && r->fingerprint == m_rec.fingerprint;

    m_loading = true;
    m_has = r != nullptr;
    m_rec = r ? *r : Recording();
    m_empty->setVisible(!m_has);
    m_form->setVisible(m_has);

    if (m_has) {
        if (m_title->text() != m_rec.title)
            m_title->setText(m_rec.title);
        m_title->setPlaceholderText(QFileInfo(m_rec.fileName).completeBaseName());
        m_status->setCurrentIndex(m_rec.status);
        m_rating->setRating(m_rec.rating);
        m_color->setCurrentIndex(m_rec.color);
        const int keyIndex = m_key->findData(m_rec.musicalKey);
        m_key->setCurrentIndex(keyIndex < 0 ? 0 : keyIndex);
        m_bpm->setValue(m_rec.bpm);
        if (!sameRecording || m_notes->toPlainText() != m_rec.notes)
            m_notes->setPlainText(m_rec.notes);
        if (!sameRecording)
            m_tagInput->clear();
        rebuildTagChips();
        updateFileInfo();
        m_wave->setWaveform(m_rec.waveform);
        if (!sameRecording)
            m_wave->setProgress(-1);
    }
    m_notesDirty = false;
    m_loading = false;
}

void DetailPanel::refreshFacts(const Recording &r)
{
    if (!m_has || r.fingerprint != m_rec.fingerprint)
        return;
    m_rec.durationMs = r.durationMs;
    m_rec.waveform = r.waveform;
    m_wave->setWaveform(r.waveform);
    updateFileInfo();
}

void DetailPanel::updateFileInfo()
{
    QStringList facts;
    if (m_rec.recordedAt.isValid())
        facts << QLocale().toString(m_rec.recordedAt, QLocale::ShortFormat);
    if (m_rec.durationMs > 0)
        facts << Meta::formatDuration(m_rec.durationMs);
    facts << QLocale().formattedDataSize(m_rec.size);
    const QString folder = m_rec.relativeDir.isEmpty() ? QString() : m_rec.relativeDir + '/';
    m_fileInfo->setText(QStringLiteral("%1<b>%2</b><br>%3")
                            .arg(folder.toHtmlEscaped(), m_rec.fileName.toHtmlEscaped(),
                                 facts.join(QStringLiteral(" · ")).toHtmlEscaped()));
    m_fileInfo->setToolTip(QDir::toNativeSeparators(m_rec.path));
}

void DetailPanel::setKnownTags(const QStringList &tags)
{
    if (m_tagModel->stringList() != tags)
        m_tagModel->setStringList(tags);
}

void DetailPanel::addTagsFromText(const QString &text)
{
    if (!m_has)
        return;
    bool changed = false;
    for (const QString &part : text.split(',', Qt::SkipEmptyParts)) {
        const QString t = Meta::normaliseTag(part);
        if (!t.isEmpty() && !m_rec.tags.contains(t)) {
            m_rec.tags << t;
            changed = true;
        }
    }
    m_tagInput->clear();
    if (changed) {
        m_rec.tags.sort();
        rebuildTagChips();
        commit();
    }
}

void DetailPanel::rebuildTagChips()
{
    m_tagFlow->clearWidgets();
    if (m_rec.tags.isEmpty()) {
        auto *none = new QLabel(tr("No tags yet"));
        m_tagFlow->addWidget(none);
    }
    for (const QString &tag : m_rec.tags) {
        auto *b = new QToolButton;
        b->setText(tag + QStringLiteral("  ×"));
        b->setToolTip(tr("Remove tag \"%1\"").arg(tag));
        b->setCursor(Qt::PointingHandCursor);
        const QColor c = Meta::tagColor(tag);
        b->setStyleSheet(QStringLiteral(
            "QToolButton { background: %1; color: %2; border: none; border-radius: 10px; padding: 3px 9px; }"
            "QToolButton:hover { background: %3; }")
                             .arg(c.name(), Meta::textColorOn(c).name(), c.darker(120).name()));
        connect(b, &QToolButton::clicked, this, [this, tag] {
            m_rec.tags.removeAll(tag);
            rebuildTagChips();
            commit();
        });
        m_tagFlow->addWidget(b);
    }
    m_tagChips->updateGeometry();
}

void DetailPanel::focusTitle()
{
    if (!m_has)
        return;
    m_title->setFocus();
    m_title->selectAll();
}

void DetailPanel::focusTagInput()
{
    if (m_has)
        m_tagInput->setFocus();
}

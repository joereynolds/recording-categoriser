#include "DetailPanel.h"

#include "FlowLayout.h"
#include "StarRating.h"

#include <QComboBox>
#include <QCompleter>
#include <QDir>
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
    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(10, 10, 10, 10);

    m_empty = new QLabel(tr("Select a recording to see and edit its details."));
    m_empty->setAlignment(Qt::AlignCenter);
    m_empty->setWordWrap(true);
    m_empty->setEnabled(false);
    outer->addWidget(m_empty, 1);

    m_form = new QWidget;
    auto *v = new QVBoxLayout(m_form);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(8);

    m_title = new QLineEdit;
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
    v->addWidget(m_fileInfo);

    auto *buttons = new QHBoxLayout;
    auto *play = new QPushButton(style()->standardIcon(QStyle::SP_MediaPlay), tr("Play"));
    auto *reveal = new QPushButton(style()->standardIcon(QStyle::SP_DirOpenIcon), tr("Show in folder"));
    buttons->addWidget(play);
    buttons->addWidget(reveal);
    buttons->addStretch();
    v->addLayout(buttons);
    connect(play, &QPushButton::clicked, this, &DetailPanel::playRequested);
    connect(reveal, &QPushButton::clicked, this, [this] { emit showInFolderRequested(m_rec.path); });

    auto *form = new QFormLayout;
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);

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

    setRecording(nullptr);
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
    }
    m_notesDirty = false;
    m_loading = false;
}

void DetailPanel::refreshFacts(const Recording &r)
{
    if (!m_has || r.fingerprint != m_rec.fingerprint)
        return;
    m_rec.durationMs = r.durationMs;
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
    m_fileInfo->setText(QStringLiteral("<span style='color:gray'>%1<b>%2</b><br>%3</span>")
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
        none->setEnabled(false);
        m_tagFlow->addWidget(none);
    }
    for (const QString &tag : m_rec.tags) {
        auto *b = new QToolButton;
        b->setText(tag + QStringLiteral("  ×"));
        b->setToolTip(tr("Remove tag \"%1\"").arg(tag));
        b->setCursor(Qt::PointingHandCursor);
        const QColor c = Meta::tagColor(tag);
        b->setStyleSheet(QStringLiteral(
            "QToolButton { background: %1; color: %2; border: none; border-radius: 9px; padding: 2px 8px; }"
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

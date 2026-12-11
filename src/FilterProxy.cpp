#include "FilterProxy.h"

#include "RecordingModel.h"

template <typename F> void FilterProxy::changeFilter(F &&f)
{
#if QT_VERSION >= QT_VERSION_CHECK(6, 10, 0)
    beginFilterChange();
    f();
    endFilterChange(QSortFilterProxyModel::Direction::Rows);
#else
    f();
    invalidateFilter();
#endif
}

void FilterProxy::setSearchText(const QString &text)
{
    changeFilter([&] { m_words = text.split(' ', Qt::SkipEmptyParts); });
}

void FilterProxy::setStatusFilter(int status)
{
    changeFilter([&] { m_status = status; });
}

void FilterProxy::setColorFilter(int color)
{
    changeFilter([&] { m_color = color; });
}

void FilterProxy::setRatingFilter(int rating)
{
    changeFilter([&] { m_rating = rating; });
}

void FilterProxy::setTagFilter(const QSet<QString> &tags)
{
    changeFilter([&] { m_tags = tags; });
}

bool FilterProxy::filterAcceptsRow(int sourceRow, const QModelIndex &) const
{
    auto *model = qobject_cast<RecordingModel *>(sourceModel());
    if (!model)
        return true;
    const Recording &r = model->at(sourceRow);

    if (r.archived != (m_status == StatusArchived))
        return false;
    if (m_status == StatusActive && r.status == Meta::Discard)
        return false;
    if (m_status >= 0 && r.status != m_status)
        return false;
    if (m_color >= 0 && r.color != m_color)
        return false;
    if (m_rating >= 0 && r.rating != m_rating)
        return false;
    for (const QString &tag : m_tags) {
        if (tag == UntaggedToken) {
            if (!r.tags.isEmpty())
                return false;
        } else if (!r.tags.contains(tag)) {
            return false;
        }
    }
    if (!m_words.isEmpty()) {
        const QString hay = QStringList{r.displayTitle(), r.fileName, r.relativeDir, r.notes,
                                        r.tags.join(' '), r.musicalKey, Meta::statusName(r.status)}
                                .join('\n');
        for (const QString &w : m_words)
            if (!hay.contains(w, Qt::CaseInsensitive))
                return false;
    }
    return true;
}

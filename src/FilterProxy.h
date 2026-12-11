#pragma once

#include <QSet>
#include <QSortFilterProxyModel>
#include <QStringList>

class FilterProxy : public QSortFilterProxyModel {
    Q_OBJECT
public:
    static constexpr int StatusActive = -2; // everything except Discard
    static constexpr int StatusAll = -1; // everything not archived
    static constexpr int StatusArchived = -3;
    static constexpr int ColorAny = -1;
    static constexpr int RatingAny = -1; // 0 = unrated, 1..5 = exactly that many stars
    inline static const QString UntaggedToken = QStringLiteral("\n untagged");

    using QSortFilterProxyModel::QSortFilterProxyModel;

    void setSearchText(const QString &text);
    void setStatusFilter(int status);
    bool showingArchived() const { return m_status == StatusArchived; }
    void setColorFilter(int color);
    void setRatingFilter(int rating);
    void setTagFilter(const QSet<QString> &tags); // all must match

protected:
    bool filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const override;

private:
    template <typename F> void changeFilter(F &&f);
    QStringList m_words;
    int m_status = StatusActive;
    int m_color = ColorAny;
    int m_rating = RatingAny;
    QSet<QString> m_tags;
};

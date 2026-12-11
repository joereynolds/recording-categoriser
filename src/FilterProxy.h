#pragma once

#include <QSet>
#include <QSortFilterProxyModel>
#include <QStringList>

class FilterProxy : public QSortFilterProxyModel {
    Q_OBJECT
public:
    static constexpr int StatusActive = -2; // everything except Discard
    static constexpr int StatusAll = -1;
    static constexpr int ColorAny = -1;
    inline static const QString UntaggedToken = QStringLiteral("\n untagged");

    using QSortFilterProxyModel::QSortFilterProxyModel;

    void setSearchText(const QString &text);
    void setStatusFilter(int status);
    void setColorFilter(int color);
    void setTagFilter(const QSet<QString> &tags); // all must match

protected:
    bool filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const override;

private:
    template <typename F> void changeFilter(F &&f);
    QStringList m_words;
    int m_status = StatusActive;
    int m_color = ColorAny;
    QSet<QString> m_tags;
};

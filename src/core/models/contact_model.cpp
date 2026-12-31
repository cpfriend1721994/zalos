#include "contact_model.h"
#include "base/dense_hash.h"
#include "list_diff.h"
#include "base/text_fold.h"
#include <algorithm>
#include <iterator>
#include <utility>

namespace Zalos::Core::Models {

ContactModel::ContactModel(QObject* parent)
    : QAbstractListModel(parent) {
}

QString ContactModel::idAtRow(int row) const {
    if (row < 0 || row >= m_filteredIndices.size()) return {};
    return m_allItems.at(m_filteredIndices.at(row)).id;
}

QString ContactModel::nameAtRow(int row) const {
    if (row < 0 || row >= m_filteredIndices.size()) return {};
    return m_allItems.at(m_filteredIndices.at(row)).name;
}

QString ContactModel::avatarAtRow(int row) const {
    if (row < 0 || row >= m_filteredIndices.size()) return {};
    return m_allItems.at(m_filteredIndices.at(row)).avatarUrl;
}

bool ContactModel::isPersonAtRow(int row) const {
    if (row < 0 || row >= m_filteredIndices.size()) return false;
    const ContactItem& item = m_allItems.at(m_filteredIndices.at(row));
    return !item.isGroup && item.category != QLatin1String("deleted") && item.category != QLatin1String("oa");
}

int ContactModel::rowCount(const QModelIndex& parent) const {
    if (parent.isValid()) {
        return 0;
    }
    return m_filteredIndices.size();
}

QVariant ContactModel::data(const QModelIndex& index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= m_filteredIndices.size()) {
        return QVariant();
    }

    const auto& item = m_allItems.at(m_filteredIndices.at(index.row()));
    switch (role) {
        case IdRole:
            return item.id;
        case NameRole:
            return item.name;
        case AvatarUrlRole:
            return item.avatarUrl;
        case IsOnlineRole:
            return item.isOnline;
        case IsGroupRole:
            return item.isGroup;
        case MemberCountRole:
            return item.memberCount;
        case CategoryRole:
            return item.category;
        case SubtitleRole:
            return item.foldedNote.isEmpty() || !m_searchQuery.isEmpty() ? item.subtitle : QString();
        case IsCloseRole:
            return item.isClose;
        default:
            return QVariant();
    }
}

QHash<int, QByteArray> ContactModel::roleNames() const {
    static const QHash<int, QByteArray> kRoles{
        {IdRole, "id"},
        {NameRole, "name"},
        {AvatarUrlRole, "avatarUrl"},
        {IsOnlineRole, "isOnline"},
        {IsGroupRole, "isGroup"},
        {MemberCountRole, "memberCount"},
        {CategoryRole, "category"},
        {SubtitleRole, "subtitle"},
        {IsCloseRole, "isClose"}
    };
    return kRoles;
}

void ContactModel::recomputeCounts() {
    int friends = 0;
    int close = 0;
    int groups = 0;
    int invites = 0;
    int oas = 0;
    int strangers = 0;
    int deleted = 0;
    for (const auto& item : m_allItems) {
        if (item.category == QLatin1String("deleted")) ++deleted;
        if (item.category == QLatin1String("oa")) ++oas;
        if (item.category == QLatin1String("strangers")) ++strangers;
        if (!item.isGroup && item.category == QLatin1String("friends")) ++friends;
        if (item.isClose) ++close;
        if (item.isGroup || item.category == QLatin1String("groups")) ++groups;
        if (item.category == QLatin1String("invites")) ++invites;
    }
    m_friendCount = friends;
    m_closeCount = close;
    m_groupCount = groups;
    m_inviteCount = invites;
    m_oaCount = oas;
    m_strangerCount = strangers;
    m_deletedCount = deleted;
}

void ContactModel::setCategoryFilter(const QString& category) {
    if (m_activeCategory != category) {
        m_activeCategory = category;
        applyFilter();
        emit filterChanged();
    }
}

void ContactModel::setSearchFilter(const QString& query) {
    if (m_searchQuery != query) {
        const bool toggled = m_searchQuery.isEmpty() != query.isEmpty();
        m_searchQuery = query;
        applyFilter();
        if (toggled && !m_filteredIndices.isEmpty()) emit dataChanged(index(0), index(int(m_filteredIndices.size()) - 1), {SubtitleRole});
        emit filterChanged();
    }
}

namespace {
struct ContactRowKey {
    QString id;
    int src{-1};
};

QVector<int> diffContactRoles(const ContactItem& a, const ContactItem& b) {
    QVector<int> roles;
    if (a.id != b.id) roles << ContactModel::IdRole;
    if (a.name != b.name) roles << ContactModel::NameRole;
    if (a.avatarUrl != b.avatarUrl) roles << ContactModel::AvatarUrlRole;
    if (a.isOnline != b.isOnline) roles << ContactModel::IsOnlineRole;
    if (a.isGroup != b.isGroup) roles << ContactModel::IsGroupRole;
    if (a.memberCount != b.memberCount) roles << ContactModel::MemberCountRole;
    if (a.category != b.category) roles << ContactModel::CategoryRole;
    if (a.subtitle != b.subtitle) roles << ContactModel::SubtitleRole;
    if (a.isClose != b.isClose) roles << ContactModel::IsCloseRole;
    return roles;
}
}

void ContactModel::reindex() {
    m_index.clear();
    m_index.reserve(m_allItems.size());
    for (int i = 0; i < m_allItems.size(); ++i) m_index.insert_or_assign(m_allItems.at(i).id, i);
}

void ContactModel::reindexFilteredRows(int first, int last) {
    last = qMin(last, m_filteredIndices.size() - 1);
    for (int row = qMax(first, 0); row <= last; ++row) {
        m_filteredRow.insert_or_assign(m_allItems.at(m_filteredIndices.at(row)).id, row);
    }
}

void ContactModel::resetFiltered(QVector<int>&& value) {
    m_filteredIndices = std::move(value);
    m_filteredRow.clear();
    m_filteredRow.reserve(m_filteredIndices.size());
    reindexFilteredRows(0, m_filteredIndices.size() - 1);
}

void ContactModel::publishFiltered(QVector<int> next, const QVector<ContactItem>* prevAll) {
    if (m_filteredIndices.isEmpty() || next.isEmpty()) {
        beginResetModel();
        resetFiltered(std::move(next));
        endResetModel();
        return;
    }
    const QVector<ContactItem>& oldAll = prevAll ? *prevAll : m_allItems;
    QVector<ContactRowKey> curKeys;
    curKeys.reserve(m_filteredIndices.size());
    for (int idx : m_filteredIndices) curKeys.append({oldAll.at(idx).id, idx});
    QVector<ContactRowKey> nextKeys;
    nextKeys.reserve(next.size());
    for (int idx : next) nextKeys.append({m_allItems.at(idx).id, idx});

    bool didReset = false;
    ListDiffOps<ContactRowKey> ops;
    ops.reset = [this, &next, &didReset](QVector<ContactRowKey>&&) {
        didReset = true;
        beginResetModel();
        resetFiltered(std::move(next));
        endResetModel();
    };
    ops.removeRows = [this, &curKeys](int first, int last, const std::function<void()>& mutate) {
        beginRemoveRows(QModelIndex(), first, last);
        for (int row = first; row <= last; ++row) m_filteredRow.erase(curKeys.at(row).id);
        mutate();
        m_filteredIndices.remove(first, last - first + 1);
        endRemoveRows();
    };
    ops.moveRow = [this](int from, int to, const std::function<void()>& mutate) {
        beginMoveRows(QModelIndex(), from, from, QModelIndex(), to);
        mutate();
        m_filteredIndices.move(from, to);
        endMoveRows();
    };
    ops.insertRows = [this, &curKeys](int first, int last, const std::function<void()>& mutate) {
        beginInsertRows(QModelIndex(), first, last);
        mutate();
        const int count = last - first + 1;
        m_filteredIndices.insert(first, count, -1);
        for (int k = 0; k < count; ++k) m_filteredIndices[first + k] = curKeys[first + k].src;
        endInsertRows();
    };
    ops.changed = [this, &curKeys](int row, const QVector<int>& roles) {
        m_filteredIndices[row] = curKeys.at(row).src;
        m_filteredRow.insert_or_assign(curKeys.at(row).id, row);
        emit dataChanged(index(row), index(row), roles);
    };
    if (prevAll) {
        const auto diffFn = [prevAll, this](const ContactRowKey& a, const ContactRowKey& b) {
            return diffContactRoles(prevAll->at(a.src), m_allItems.at(b.src));
        };
        applyKeyedListDiff(curKeys, std::move(nextKeys), diffFn, ops);
    } else {
        applyKeyedListDiff(
            curKeys, std::move(nextKeys), [](const ContactRowKey&, const ContactRowKey&) { return QVector<int>{}; }, ops);
    }
    if (!didReset) {
        m_filteredIndices.resize(curKeys.size());
        m_filteredRow.clear();
        m_filteredRow.reserve(curKeys.size());
        for (int row = 0; row < curKeys.size(); ++row) {
            m_filteredIndices[row] = curKeys.at(row).src;
            m_filteredRow.insert_or_assign(curKeys.at(row).id, row);
        }
    }
}

bool ContactModel::inCategory(const ContactItem& item) const {
    if (m_activeCategory == QLatin1String("close")) return item.isClose;
    if (m_activeCategory == QLatin1String("today")) return item.category == QLatin1String("friends");
    return m_activeCategory.isEmpty() || item.category == m_activeCategory;
}

void ContactModel::applyFilter(const QVector<ContactItem>* prevAll) {
    QVector<int> next;
    next.reserve(m_allItems.size());
    const QStringList terms = foldTerms(m_searchQuery);
    const bool hasQuery = !m_searchQuery.isEmpty();
    for (int i = 0; i < m_allItems.size(); ++i) {
        const auto& item = m_allItems.at(i);
        if (!inCategory(item)) continue;
        const bool matchesSearch = !hasQuery
            || (terms.isEmpty() ? item.name.contains(m_searchQuery, Qt::CaseInsensitive)
                                : containsAllTerms(item.foldedName, terms)
                                      || (!item.foldedNote.isEmpty() && containsAllTerms(item.foldedName + QLatin1Char(' ') + item.foldedNote, terms)));
        if (matchesSearch) next.append(i);
    }

    publishFiltered(std::move(next), prevAll);
    emit countChanged();
}

bool ContactModel::sameContacts(const QVector<ContactItem>& items) const {
    if (items.size() != m_allItems.size()) return false;
    StringMap<const ContactItem*> byId;
    byId.reserve(items.size());
    for (const ContactItem& item : items) byId.insert_or_assign(item.id, &item);
    if (int(byId.size()) != items.size()) return false;
    for (const ContactItem& mine : m_allItems) {
        const ContactItem* theirs = denseValue(byId, mine.id, static_cast<const ContactItem*>(nullptr));
        if (!theirs || theirs->name != mine.name || theirs->avatarUrl != mine.avatarUrl || theirs->isGroup != mine.isGroup
            || theirs->isOnline != mine.isOnline
            || theirs->memberCount != mine.memberCount || theirs->category != mine.category || theirs->subtitle != mine.subtitle
            || theirs->isClose != mine.isClose)
            return false;
    }
    return true;
}

QVector<ContactItem> ContactModel::sortedByName(const QVector<ContactItem>& items) const {
    QVector<int> order(items.size());
    for (int i = 0; i < order.size(); ++i) order[i] = i;
    std::stable_sort(order.begin(), order.end(), [&items](int a, int b) {
        return items.at(a).name.localeAwareCompare(items.at(b).name) < 0;
    });

    QVector<ContactItem> sorted;
    sorted.reserve(items.size());
    for (int idx : std::as_const(order)) {
        ContactItem item = items.at(idx);
        if (item.foldedName.isEmpty()) {
            const int known = denseValue(m_index, item.id, -1);
            const bool sameName = known >= 0 && m_allItems.at(known).name == item.name;
            item.foldedName = sameName ? m_allItems.at(known).foldedName : foldForSearch(item.name);
        }
        sorted.append(std::move(item));
    }
    return sorted;
}

void ContactModel::setContacts(const QVector<ContactItem>& items) {
    if (sameContacts(items)) return;
    const QVector<ContactItem> prevAll = std::exchange(m_allItems, sortedByName(items));
    reindex();
    recomputeCounts();
    applyFilter(&prevAll);
}

void ContactModel::setOnlineIds(const QSet<QString>& ids) {
    QVector<bool> changedAll(m_allItems.size(), false);
    for (int i = 0; i < m_allItems.size(); ++i) {
        ContactItem& item = m_allItems[i];
        const bool online = ids.contains(item.id);
        if (item.isOnline != online) {
            item.isOnline = online;
            changedAll[i] = true;
        }
    }
    const QList<int> roles{IsOnlineRole};
    forEachMarkedRun(
        m_filteredIndices.size(), [&](int row) { return changedAll.at(m_filteredIndices.at(row)); },
        [&](int first, int last) { emit dataChanged(index(first), index(last), roles); });
}

void ContactModel::setOnline(const QString& id, bool online) {
    const int i = denseValue(m_index, id, -1);
    if (i < 0 || m_allItems[i].isOnline == online) return;
    m_allItems[i].isOnline = online;
    const int row = denseValue(m_filteredRow, id, -1);
    if (row >= 0) emit dataChanged(index(row), index(row), {IsOnlineRole});
}

void ContactModel::clearAll() {
    beginResetModel();
    m_allItems.clear();
    m_filteredIndices.clear();
    m_index.clear();
    m_filteredRow.clear();
    m_friendCount = 0;
    m_closeCount = 0;
    m_groupCount = 0;
    m_inviteCount = 0;
    m_oaCount = 0;
    m_strangerCount = 0;
    m_deletedCount = 0;
    endResetModel();
    emit countChanged();
}

}

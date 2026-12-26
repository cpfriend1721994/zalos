#include "contact_model.h"
#include "base/dense_hash.h"
#include "list_diff.h"
#include "base/text_fold.h"
#include <algorithm>
#include <iterator>

namespace Zalos::Core::Models {

ContactModel::ContactModel(QObject* parent)
    : QAbstractListModel(parent) {
}

QString ContactModel::idAtRow(int row) const {
    if (row < 0 || row >= m_filteredItems.size()) return {};
    return m_filteredItems.at(row).id;
}

QString ContactModel::nameAtRow(int row) const {
    if (row < 0 || row >= m_filteredItems.size()) return {};
    return m_filteredItems.at(row).name;
}

QString ContactModel::avatarAtRow(int row) const {
    if (row < 0 || row >= m_filteredItems.size()) return {};
    return m_filteredItems.at(row).avatarUrl;
}

bool ContactModel::isPersonAtRow(int row) const {
    if (row < 0 || row >= m_filteredItems.size()) return false;
    const ContactItem& item = m_filteredItems.at(row);
    return !item.isGroup && item.category != QLatin1String("deleted") && item.category != QLatin1String("oa");
}

int ContactModel::rowCount(const QModelIndex& parent) const {
    if (parent.isValid()) {
        return 0;
    }
    return m_filteredItems.size();
}

QVariant ContactModel::data(const QModelIndex& index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= m_filteredItems.size()) {
        return QVariant();
    }

    const auto& item = m_filteredItems.at(index.row());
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
            return item.subtitle;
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
        {SubtitleRole, "subtitle"}
    };
    return kRoles;
}

void ContactModel::recomputeCounts() {
    int friends = 0;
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
        if (item.isGroup || item.category == QLatin1String("groups")) ++groups;
        if (item.category == QLatin1String("invites")) ++invites;
    }
    m_friendCount = friends;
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
        m_searchQuery = query;
        applyFilter();
        emit filterChanged();
    }
}

namespace {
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
    return roles;
}
}

void ContactModel::publishFiltered(QVector<ContactItem> next) {
    ListDiffOps<ContactItem> ops;
    ops.reset = [this](QVector<ContactItem>&& value) {
        beginResetModel();
        m_filteredItems = std::move(value);
        endResetModel();
    };
    ops.removeRows = [this](int first, int last, const std::function<void()>& mutate) {
        beginRemoveRows(QModelIndex(), first, last);
        mutate();
        endRemoveRows();
    };
    ops.moveRow = [this](int from, int to, const std::function<void()>& mutate) {
        beginMoveRows(QModelIndex(), from, from, QModelIndex(), to);
        mutate();
        endMoveRows();
    };
    ops.insertRows = [this](int first, int last, const std::function<void()>& mutate) {
        beginInsertRows(QModelIndex(), first, last);
        mutate();
        endInsertRows();
    };
    ops.changed = [this](int row, const QVector<int>& roles) { emit dataChanged(index(row), index(row), roles); };
    applyKeyedListDiff(m_filteredItems, std::move(next), diffContactRoles, ops);
}

void ContactModel::applyFilter() {
    QVector<ContactItem> next;
    const QStringList terms = foldTerms(m_searchQuery);
    const bool hasQuery = !m_searchQuery.isEmpty();
    for (const auto& item : m_allItems) {
        const bool matchesCategory = m_activeCategory.isEmpty() || (item.category == m_activeCategory);
        if (!matchesCategory) continue;
        const bool matchesSearch = !hasQuery
            || (terms.isEmpty() ? item.name.contains(m_searchQuery, Qt::CaseInsensitive)
                                : containsAllTerms(item.foldedName, terms));
        if (matchesSearch) next.append(item);
    }

    publishFiltered(std::move(next));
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
            || theirs->memberCount != mine.memberCount || theirs->category != mine.category || theirs->subtitle != mine.subtitle)
            return false;
    }
    return true;
}

void ContactModel::rankNames(const QVector<ContactItem>& items) {
    const auto collatesBefore = [](const RankedName& a, const RankedName& b) {
        return a.name.localeAwareCompare(b.name) < 0;
    };
    StringSet unseen;
    unseen.reserve(items.size());
    for (const ContactItem& item : items) unseen.insert(item.name);

    QVector<RankedName> kept;
    kept.reserve(m_nameOrder.size());
    bool tieKept = false;
    for (RankedName& entry : m_nameOrder) {
        if (!entry.tiedWithPrevious) tieKept = false;
        if (!unseen.erase(entry.name)) continue;
        entry.tiedWithPrevious = tieKept;
        tieKept = true;
        kept.append(std::move(entry));
    }

    QVector<RankedName> added;
    added.reserve(qsizetype(unseen.size()));
    for (const QString& name : unseen) added.append(RankedName{name, foldForSearch(name)});
    std::sort(added.begin(), added.end(), collatesBefore);

    QVector<RankedName> merged;
    merged.reserve(kept.size() + added.size());
    auto next = kept.begin();
    for (RankedName& entry : added) {
        const auto at = std::lower_bound(next, kept.end(), entry, collatesBefore);
        std::move(next, at, std::back_inserter(merged));
        next = at;
        entry.tiedWithPrevious = !merged.isEmpty() && !collatesBefore(merged.constLast(), entry);
        if (next != kept.end() && !collatesBefore(entry, *next)) next->tiedWithPrevious = true;
        merged.append(std::move(entry));
    }
    std::move(next, kept.end(), std::back_inserter(merged));

    int rank = 0;
    for (RankedName& entry : merged) {
        if (!entry.tiedWithPrevious) ++rank;
        entry.rank = rank;
    }
    m_nameOrder = std::move(merged);
}

QVector<ContactItem> ContactModel::sortedByName(const QVector<ContactItem>& items) {
    rankNames(items);
    StringMap<const RankedName*> byName;
    byName.reserve(m_nameOrder.size());
    for (const RankedName& entry : std::as_const(m_nameOrder)) byName.insert_or_assign(entry.name, &entry);

    QVector<std::pair<int, int>> order;
    order.reserve(items.size());
    for (int i = 0; i < items.size(); ++i) {
        order.emplaceBack(denseValue(byName, items.at(i).name, static_cast<const RankedName*>(nullptr))->rank, i);
    }
    std::sort(order.begin(), order.end());

    QVector<ContactItem> sorted;
    sorted.reserve(items.size());
    for (const auto& slot : std::as_const(order)) {
        ContactItem item = items.at(slot.second);
        if (item.foldedName.isEmpty()) {
            item.foldedName = denseValue(byName, item.name, static_cast<const RankedName*>(nullptr))->folded;
        }
        sorted.append(std::move(item));
    }
    return sorted;
}

void ContactModel::setContacts(const QVector<ContactItem>& items) {
    if (sameContacts(items)) return;
    m_allItems = sortedByName(items);
    recomputeCounts();
    applyFilter();
}

void ContactModel::setOnlineIds(const QSet<QString>& ids) {
    for (auto& item : m_allItems) item.isOnline = ids.contains(item.id);
    int runStart = -1;
    for (int row = 0; row < m_filteredItems.size(); ++row) {
        const bool online = ids.contains(m_filteredItems[row].id);
        if (m_filteredItems[row].isOnline != online) {
            m_filteredItems[row].isOnline = online;
            if (runStart < 0) runStart = row;
        } else if (runStart >= 0) {
            emit dataChanged(index(runStart), index(row - 1), {IsOnlineRole});
            runStart = -1;
        }
    }
    if (runStart >= 0) {
        emit dataChanged(index(runStart), index(m_filteredItems.size() - 1), {IsOnlineRole});
    }
}

void ContactModel::setOnline(const QString& id, bool online) {
    for (auto& item : m_allItems) {
        if (item.id == id) item.isOnline = online;
    }
    for (int row = 0; row < m_filteredItems.size(); ++row) {
        if (m_filteredItems[row].id != id || m_filteredItems[row].isOnline == online) continue;
        m_filteredItems[row].isOnline = online;
        emit dataChanged(index(row), index(row), {IsOnlineRole});
    }
}

void ContactModel::clearAll() {
    beginResetModel();
    m_allItems.clear();
    m_filteredItems.clear();
    m_nameOrder.clear();
    m_friendCount = 0;
    m_groupCount = 0;
    m_inviteCount = 0;
    m_oaCount = 0;
    m_strangerCount = 0;
    m_deletedCount = 0;
    endResetModel();
    emit countChanged();
}

}

#include "conversation_model.h"
#include "list_diff.h"
#include "message_model.h"
#include "base/notice_localizer.h"
#include "base/text_fold.h"
#include <algorithm>
#include <utility>

namespace Zalos::Core::Models {

ConversationModel::ConversationModel(QObject* parent)
    : QAbstractListModel(parent) {
    clearAll();
}

int ConversationModel::rowCount(const QModelIndex& parent) const {
    if (parent.isValid()) return 0;
    return m_filteredIndices.size();
}

QVariant ConversationModel::data(const QModelIndex& index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= m_filteredIndices.size()) {
        return {};
    }

    const auto& item = m_allItems.at(m_filteredIndices.at(index.row()));
    switch (role) {
        case IdRole: return item.id;
        case NameRole: return item.name;
        case LastMessageRole: return item.lastMessage;
        case TimestampRole: return item.timestampStr;
        case UnreadCountRole: return item.unreadCount;
        case IsOnlineRole: return item.isOnline;
        case IsPinnedRole: return item.isPinned;
        case IsMutedRole: return item.isMuted;
        case AvatarUrlRole: return item.avatarUrl;
        case CategoryRole: return item.category;
        case SenderPrefixRole: return item.senderPrefix;
        case MemberCountRole: return item.memberCount;
        case TagRole: return item.tag;
        case TagColorRole: return item.tagColor;
        case LabelIdRole: return item.labelId;
        case IsGroupRole: return item.isGroup;
        case LastTsRole: return item.lastTs;
        case IsTypingRole: return item.isTyping;
        case TypingNameRole: return denseValue(m_typing, item.id);
        case DraftRole: return denseValue(m_drafts, item.id);
        case MemberAvatarsRole: return memberAvatars(item.id);
        case HasUnreadMentionRole: return item.hasUnreadMention;
        case IsHiddenRole: return m_hiddenIds.contains(item.id);
        case IsOfficialRole: return isOfficialAccount(item);
        case IsArchivedRole: return m_archivedIds.contains(item.id);
        case PreviewTextRole: return previewTextFor(item);
        default: return {};
    }
}

QHash<int, QByteArray> ConversationModel::roleNames() const {
    static const QHash<int, QByteArray> kRoles{
        {IdRole, "id"},
        {NameRole, "name"},
        {LastMessageRole, "lastMessage"},
        {TimestampRole, "timestamp"},
        {UnreadCountRole, "unreadCount"},
        {IsOnlineRole, "isOnline"},
        {IsPinnedRole, "isPinned"},
        {IsMutedRole, "isMuted"},
        {AvatarUrlRole, "avatarUrl"},
        {CategoryRole, "category"},
        {SenderPrefixRole, "senderPrefix"},
        {MemberCountRole, "memberCount"},
        {TagRole, "tag"},
        {TagColorRole, "tagColor"},
        {LabelIdRole, "labelId"},
        {IsGroupRole, "isGroup"},
        {LastTsRole, "lastTs"},
        {IsTypingRole, "isTyping"},
        {TypingNameRole, "typingName"},
        {DraftRole, "draft"},
        {MemberAvatarsRole, "memberAvatars"},
        {HasUnreadMentionRole, "hasUnreadMention"},
        {IsHiddenRole, "isHidden"},
        {IsOfficialRole, "isOfficial"},
        {IsArchivedRole, "isArchived"},
        {PreviewTextRole, "previewText"}
    };
    return kRoles;
}

void ConversationModel::setCategoryFilter(const QString& category) {
    if (m_activeCategory != category) {
        m_activeCategory = category;
        applyFilter();
        emit filterChanged();
    }
}

void ConversationModel::setSearchFilter(const QString& query) {
    if (m_searchQuery != query) {
        m_searchQuery = query;
        m_searchTerms = foldTerms(m_searchQuery);
        applyFilter();
        if (m_searchTerms.isEmpty()) trimMemory();
        emit filterChanged();
    }
}

void ConversationModel::beginBatch() {
    ++m_batchDepth;
}

void ConversationModel::endBatch() {
    if (m_batchDepth == 0 || --m_batchDepth > 0) return;
    const StringSet touched = std::exchange(m_pendingFilterIds, {});
    if (m_filterDirty || touched.size() > 1) {
        applyFilter();
        for (const QString& id : touched) {
            if (const int row = filteredRow(id); row >= 0) emit dataChanged(index(row), index(row));
        }
    } else if (!touched.empty()) {
        applyFilterFor(*touched.begin(), {}, true);
    }
    if (m_unreadDirty) emitUnreadChanged();
}

void ConversationModel::emitUnreadChanged() {
    if (m_batchDepth > 0) {
        m_unreadDirty = true;
        return;
    }
    m_unreadDirty = false;
    int total = 0;
    bool mention = false;
    bool anyUnread = false;
    bool allMuted = true;
    for (const auto& item : m_allItems) {
        if (item.unreadCount <= 0 || m_hiddenIds.contains(item.id)) continue;
        total += item.unreadCount;
        anyUnread = true;
        mention = mention || item.hasUnreadMention;
        allMuted = allMuted && item.isMuted;
    }
    emit unreadCountChanged(total, mention, anyUnread && allMuted);
}

bool ConversationModel::passesFilter(const ConversationItem& item, const QStringList& terms) const {
    const bool searching = !terms.isEmpty();
    const bool isArchived = m_splitPriorityInbox && m_archivedIds.contains(item.id);
    const bool isHidden = m_hiddenIds.contains(item.id);
    if (isHidden && (!searching || m_hiddenPinReveal)) return false;
    auto typeFiltered = [&]() {
        if (m_hideStrangers && !searching && m_typeFilter != QLatin1String("stranger")
            && strangerId(item.id, item.isGroup) && !isSystemOrOfficial(item)) return true;
        if (m_labelFilter > 0 && item.labelId != m_labelFilter) return true;
        if (m_typeFilter == QLatin1String("group") && !item.isGroup) return true;
        if (m_typeFilter == QLatin1String("direct") && item.isGroup) return true;
        if (m_typeFilter == QLatin1String("friend") && (item.isGroup || !m_friendIds.contains(item.id))) return true;
        return m_typeFilter == QLatin1String("stranger")
            && (!strangerId(item.id, item.isGroup) || isSystemOrOfficial(item));
    };
    if (m_viewMode == QLatin1String("archived")) {
        if (!isArchived) return false;
    } else if (m_viewMode == QLatin1String("direct")) {
        if (isArchived) return false;
        if (item.isGroup && (!item.hasUnreadMention || item.unreadCount <= 0)) return false;
        if (!searching && typeFiltered()) return false;
    } else if (!searching) {
        if (isArchived || typeFiltered()) return false;
        if (!(m_activeCategory.isEmpty() ||
              (m_activeCategory == "unread" ? item.unreadCount > 0 : item.category == m_activeCategory)))
            return false;
    }
    if (!searching) return true;
    static const QString kFallbackGroupFolded = QStringLiteral("nhom chua dat ten unnamed group");
    static const QString kFallbackUserFolded = QStringLiteral("nguoi dung zalo zalo user");
    const QString& foldedName = !item.name.isEmpty() ? item.foldedName
                                                     : (item.isGroup ? kFallbackGroupFolded : kFallbackUserFolded);
    if (containsAllTerms(foldedName, terms)) return true;
    if (isHidden) return false;
    return containsAllTerms(foldedName + QLatin1Char(' ') + folded(item.lastMessage), terms);
}

void ConversationModel::applyFilter() {
    if (m_batchDepth > 0) {
        m_filterDirty = true;
        return;
    }
    m_filterDirty = false;
    QVector<int> next;
    next.reserve(m_allItems.size());

    const QStringList& terms = m_searchTerms;
    for (int i = 0; i < m_allItems.size(); ++i) {
        if (passesFilter(m_allItems[i], terms)) next.append(i);
    }

    std::stable_sort(next.begin(), next.end(), [this](int ai, int bi) {
        const auto& a = m_allItems[ai];
        const auto& b = m_allItems[bi];
        if (a.isPinned != b.isPinned) {
            return a.isPinned > b.isPinned;
        }
        return a.lastTs > b.lastTs;
    });

    if (m_resetPending) {
        m_resetPending = false;
        beginResetModel();
        resetFiltered(std::move(next));
        endResetModel();
        return;
    }
    publishFiltered(std::move(next));
}

QString ConversationModel::folded(const QString& text) const {
    const auto it = m_foldCache.find(text);
    if (it != m_foldCache.end()) return it->second;
    if (m_foldCache.size() > 8192) m_foldCache.clear();
    return m_foldCache.insert_or_assign(text, foldForSearch(text)).first->second;
}

namespace {
bool isPersonalFolderKey(const QString& key) {
    return key == QLatin1String("my documents") || key == QLatin1String("cloud cua toi") || key == QLatin1String("truyen file");
}

QVector<int> diffConversationRoles(const ConversationItem& a, const ConversationItem& b) {
    QVector<int> roles;
    if (a.id != b.id) roles << ConversationModel::IdRole;
    if (a.name != b.name) roles << ConversationModel::NameRole;
    if (a.lastMessage != b.lastMessage) roles << ConversationModel::LastMessageRole;
    if (a.timestampStr != b.timestampStr) roles << ConversationModel::TimestampRole;
    if (a.unreadCount != b.unreadCount) roles << ConversationModel::UnreadCountRole;
    if (a.isOnline != b.isOnline) roles << ConversationModel::IsOnlineRole;
    if (a.isPinned != b.isPinned) roles << ConversationModel::IsPinnedRole;
    if (a.avatarUrl != b.avatarUrl) roles << ConversationModel::AvatarUrlRole;
    if (a.category != b.category) roles << ConversationModel::CategoryRole;
    if (a.senderPrefix != b.senderPrefix) roles << ConversationModel::SenderPrefixRole;
    if (a.isMuted != b.isMuted) roles << ConversationModel::IsMutedRole;
    if (a.tag != b.tag) roles << ConversationModel::TagRole;
    if (a.tagColor != b.tagColor) roles << ConversationModel::TagColorRole;
    if (a.labelId != b.labelId) roles << ConversationModel::LabelIdRole;
    if (a.memberCount != b.memberCount) roles << ConversationModel::MemberCountRole;
    if (a.isGroup != b.isGroup) roles << ConversationModel::IsGroupRole;
    if (a.lastTs != b.lastTs) roles << ConversationModel::LastTsRole;
    if (a.isTyping != b.isTyping) roles << ConversationModel::IsTypingRole;
    if (a.hasUnreadMention != b.hasUnreadMention) roles << ConversationModel::HasUnreadMentionRole;
    if (a.lastMessage != b.lastMessage || a.senderPrefix != b.senderPrefix) roles << ConversationModel::PreviewTextRole;
    return roles;
}
struct FilteredRowKey {
    QString id;
    int src{-1};
};
}

void ConversationModel::publishFiltered(QVector<int> next) {
    if (m_filteredIndices.isEmpty() || next.isEmpty()) {
        beginResetModel();
        resetFiltered(std::move(next));
        endResetModel();
        return;
    }
    QVector<FilteredRowKey> curKeys;
    curKeys.reserve(m_filteredIndices.size());
    for (int idx : m_filteredIndices) curKeys.append({m_allItems[idx].id, idx});
    QVector<FilteredRowKey> nextKeys;
    nextKeys.reserve(next.size());
    for (int idx : next) nextKeys.append({m_allItems[idx].id, idx});

    ListDiffOps<FilteredRowKey> ops;
    ops.reset = [this, &next](QVector<FilteredRowKey>&&) {
        beginResetModel();
        resetFiltered(std::move(next));
        endResetModel();
    };
    ops.removeRows = [this](int first, int last, const std::function<void()>& mutate) {
        beginRemoveRows(QModelIndex(), first, last);
        for (int row = first; row <= last; ++row) m_filteredRow.erase(m_allItems[m_filteredIndices[row]].id);
        mutate();
        m_filteredIndices.remove(first, last - first + 1);
        reindexFilteredRows(first, m_filteredIndices.size() - 1);
        endRemoveRows();
    };
    ops.moveRow = [this](int from, int to, const std::function<void()>& mutate) {
        beginMoveRows(QModelIndex(), from, from, QModelIndex(), to);
        mutate();
        m_filteredIndices.move(from, to);
        reindexFilteredRows(qMin(from, to), qMax(from, to));
        endMoveRows();
    };
    ops.insertRows = [this, &curKeys](int first, int last, const std::function<void()>& mutate) {
        beginInsertRows(QModelIndex(), first, last);
        mutate();
        const int count = last - first + 1;
        m_filteredIndices.insert(first, count, -1);
        for (int k = 0; k < count; ++k) m_filteredIndices[first + k] = curKeys[first + k].src;
        reindexFilteredRows(first, m_filteredIndices.size() - 1);
        endInsertRows();
    };
    ops.changed = [](int, const QVector<int>&) {};
    applyKeyedListDiff(
        curKeys, std::move(nextKeys), [](const FilteredRowKey&, const FilteredRowKey&) { return QVector<int>{}; },
        ops);
}

void ConversationModel::applyFilterFor(const QString& convId, const QVector<int>& changedRoles, bool emitAllRoles) {
    if (m_batchDepth > 0 && !m_resetPending && indexOf(convId) >= 0) {
        m_pendingFilterIds.insert(convId);
        return;
    }
    if (m_batchDepth > 0 || m_resetPending || m_filterDirty) {
        applyFilter();
        return;
    }
    const int src = indexOf(convId);
    if (src < 0) {
        applyFilter();
        return;
    }
    const ConversationItem& item = m_allItems[src];
    const bool keep = passesFilter(item, m_searchTerms);
    const int from = filteredRow(convId);
    if (!keep) {
        if (from < 0) return;
        beginRemoveRows(QModelIndex(), from, from);
        m_filteredRow.erase(convId);
        m_filteredIndices.removeAt(from);
        reindexFilteredRows(from, m_filteredIndices.size() - 1);
        endRemoveRows();
        return;
    }
    auto comesBefore = [this, &item, src](int otherIdx) {
        const ConversationItem& other = m_allItems[otherIdx];
        return other.isPinned != item.isPinned ? other.isPinned
             : other.lastTs != item.lastTs     ? other.lastTs > item.lastTs
                                               : otherIdx < src;
    };
    int to = from;
    if (from < 0) {
        to = int(std::partition_point(m_filteredIndices.cbegin(), m_filteredIndices.cend(), comesBefore)
                 - m_filteredIndices.cbegin());
    } else if (from > 0 && !comesBefore(m_filteredIndices[from - 1])) {
        to = int(std::partition_point(m_filteredIndices.cbegin(), m_filteredIndices.cbegin() + from, comesBefore)
                 - m_filteredIndices.cbegin());
    } else if (from + 1 < m_filteredIndices.size() && comesBefore(m_filteredIndices[from + 1])) {
        to = int(std::partition_point(m_filteredIndices.cbegin() + from + 1, m_filteredIndices.cend(), comesBefore)
                 - m_filteredIndices.cbegin()) - 1;
    }
    if (from < 0) {
        beginInsertRows(QModelIndex(), to, to);
        m_filteredIndices.insert(to, src);
        reindexFilteredRows(to, m_filteredIndices.size() - 1);
        endInsertRows();
        return;
    }
    if (to != from) {
        beginMoveRows(QModelIndex(), from, from, QModelIndex(), to > from ? to + 1 : to);
        m_filteredIndices.move(from, to);
        reindexFilteredRows(qMin(from, to), qMax(from, to));
        endMoveRows();
    }
    if (emitAllRoles) {
        emit dataChanged(index(to), index(to));
    } else if (!changedRoles.isEmpty()) {
        emit dataChanged(index(to), index(to), changedRoles);
    }
}

void ConversationModel::reindex() {
    m_index.clear();
    m_index.reserve(m_allItems.size());
    for (int i = 0; i < m_allItems.size(); ++i) m_index.insert_or_assign(m_allItems[i].id, i);
}

void ConversationModel::reindexFilteredRows(int first, int last) {
    last = qMin(last, m_filteredIndices.size() - 1);
    for (int row = qMax(first, 0); row <= last; ++row) {
        m_filteredRow.insert_or_assign(m_allItems[m_filteredIndices[row]].id, row);
    }
}

void ConversationModel::resetFiltered(QVector<int>&& value) {
    m_filteredIndices = std::move(value);
    m_filteredRow.clear();
    m_filteredRow.reserve(m_filteredIndices.size());
    reindexFilteredRows(0, m_filteredIndices.size() - 1);
}

int ConversationModel::indexOf(const QString& convId) const {
    return denseValue(m_index, convId, -1);
}

int ConversationModel::filteredRow(const QString& convId) const {
    return denseValue(m_filteredRow, convId, -1);
}

void ConversationModel::stampFolded(ConversationItem& item) {
    item.foldedName = foldForSearch(item.name).simplified();
}

void ConversationModel::stampLabel(ConversationItem& item) const {
    const auto it = m_labels.constFind(item.id);
    if (it == m_labels.cend()) return;
    item.labelId = it->id;
    item.tag = it->text;
    item.tagColor = it->color;
}

void ConversationModel::addConversation(const ConversationItem& item) {
    m_allItems.append(item);
    m_index.insert_or_assign(item.id, m_allItems.size() - 1);
    stampLabel(m_allItems.last());
    stampFolded(m_allItems.last());
    applyFilterFor(item.id);
    emitUnreadChanged();
}

void ConversationModel::upsertConversation(const ConversationItem& item) {
    const int i = indexOf(item.id);
    if (i < 0) {
        addConversation(item);
        return;
    }
    ConversationItem next = item;
    stampLabel(next);
    stampFolded(next);
    const QVector<int> roles = diffConversationRoles(m_allItems[i], next);
    m_allItems[i] = std::move(next);
    applyFilterFor(item.id, roles);
    emitUnreadChanged();
}

void ConversationModel::setConversations(const QVector<ConversationItem>& items) {
    m_allItems = items;
    for (auto& item : m_allItems) {
        stampLabel(item);
        stampFolded(item);
    }
    reindex();
    m_resetPending = true;
    applyFilter();
    emitUnreadChanged();
}

bool ConversationModel::contains(const QString& convId) const {
    return indexOf(convId) >= 0;
}

ConversationItem ConversationModel::conversation(const QString& convId) const {
    const int i = indexOf(convId);
    return i >= 0 ? m_allItems[i] : ConversationItem{};
}

QVariantMap ConversationModel::menuState(const QString& convId) const {
    const ConversationItem item = conversation(convId);
    return {{QStringLiteral("pinned"), item.isPinned},
            {QStringLiteral("muted"), item.isMuted},
            {QStringLiteral("unread"), item.unreadCount > 0},
            {QStringLiteral("labelId"), item.labelId}};
}

bool ConversationModel::updateProfile(const QString& convId, const QString& name, const QString& avatarUrl, int memberCount) {
    bool changed = false;
    bool nameChanged = false;
    const int i = indexOf(convId);
    if (i >= 0) {
        auto& item = m_allItems[i];
        if (!name.isEmpty() && item.name != name) {
            item.name = name;
            stampFolded(item);
            changed = true;
            nameChanged = true;
        }
        if (!avatarUrl.isEmpty() && item.avatarUrl != avatarUrl) { item.avatarUrl = avatarUrl; changed = true; }
        if (memberCount >= 0 && item.memberCount != memberCount) { item.memberCount = memberCount; changed = true; }
    }
    if (!changed) return false;
    const int row = filteredRow(convId);
    if (row >= 0) {
        const QModelIndex idx = index(row);
        emit dataChanged(idx, idx, {NameRole, AvatarUrlRole, MemberCountRole, IsOfficialRole});
    }
    if (nameChanged && (!m_searchQuery.isEmpty() || m_typeFilter == QLatin1String("stranger")))
        applyFilterFor(convId);
    return true;
}

void ConversationModel::setSenderPrefix(const QString& convId, const QString& senderPrefix) {
    const int i = indexOf(convId);
    if (i < 0 || m_allItems[i].senderPrefix == senderPrefix) return;
    m_allItems[i].senderPrefix = senderPrefix;
    const int row = filteredRow(convId);
    if (row < 0) return;
    const QModelIndex idx = index(row);
    emit dataChanged(idx, idx, {SenderPrefixRole, PreviewTextRole});
}

void ConversationModel::recordMessage(const QString& convId, const QString& preview, const QString& senderPrefix,
                                      qint64 ts, bool incrementUnread, bool hasMention) {
    const int i = indexOf(convId);
    if (i < 0) return;
    auto& item = m_allItems[i];
    QVector<int> roles;
    if (ts >= item.lastTs) {
        item.lastMessage = preview;
        item.senderPrefix = senderPrefix;
        item.lastTs = ts;
        roles << LastMessageRole << SenderPrefixRole << LastTsRole << PreviewTextRole;
    }
    if (incrementUnread) {
        item.unreadCount++;
        roles << UnreadCountRole;
        if (hasMention && !item.hasUnreadMention) {
            item.hasUnreadMention = true;
            roles << HasUnreadMentionRole;
        }
    }
    applyFilterFor(convId, roles);
    if (incrementUnread) emitUnreadChanged();
}

void ConversationModel::setPinned(const QString& convId, bool pinned) {
    const int i = indexOf(convId);
    if (i < 0 || m_allItems[i].isPinned == pinned) return;
    m_allItems[i].isPinned = pinned;
    applyFilterFor(convId, {IsPinnedRole});
}

void ConversationModel::setMuted(const QString& convId, bool muted) {
    const int i = indexOf(convId);
    if (i < 0 || m_allItems[i].isMuted == muted) return;
    m_allItems[i].isMuted = muted;
    const int row = filteredRow(convId);
    if (row >= 0) {
        const QModelIndex idx = index(row);
        emit dataChanged(idx, idx, {IsMutedRole});
    }
    emitUnreadChanged();
}

void ConversationModel::setTag(const QString& convId, const QString& tag, const QString& color) {
    const int src = indexOf(convId);
    if (src < 0) return;
    auto& item = m_allItems[src];
    if (item.tag == tag && item.tagColor == color) return;
    item.tag = tag;
    item.tagColor = color;
    const int row = filteredRow(convId);
    if (row >= 0 && row < m_filteredIndices.size()) {
        const QModelIndex idx = index(row);
        emit dataChanged(idx, idx, {TagRole, TagColorRole});
    }
}

void ConversationModel::setLabelFilter(int labelId) {
    if (labelId == m_labelFilter) return;
    m_labelFilter = labelId;
    applyFilter();
    emit filterChanged();
}

void ConversationModel::setTypeFilter(const QString& filter) {
    const QString next = (filter == QLatin1String("group")
                          || filter == QLatin1String("direct")
                          || filter == QLatin1String("friend")
                          || filter == QLatin1String("stranger"))
                         ? filter : QStringLiteral("all");
    if (next == m_typeFilter) return;
    m_typeFilter = next;
    applyFilter();
    emit filterChanged();
}

void ConversationModel::setViewMode(const QString& mode) {
    const QString next = mode.isEmpty() ? QStringLiteral("normal") : mode;
    if (next == m_viewMode) return;
    m_viewMode = next;
    applyFilter();
    emit filterChanged();
}

static bool sameStringSet(const StringSet& a, const QSet<QString>& b) {
    if (int(a.size()) != b.size()) return false;
    for (const QString& s : b) {
        if (!a.contains(s)) return false;
    }
    return true;
}

static StringSet toStringSet(const QSet<QString>& b) {
    StringSet out;
    out.reserve(b.size());
    for (const QString& s : b) out.insert(s);
    return out;
}

void ConversationModel::setHiddenThreads(const QSet<QString>& ids) {
    if (sameStringSet(m_hiddenIds, ids)) return;
    m_hiddenIds = toStringSet(ids);
    applyFilter();
    if (!m_filteredIndices.isEmpty()) emit dataChanged(index(0), index(m_filteredIndices.size() - 1), {IsHiddenRole});
    emitUnreadChanged();
    emit filterChanged();
}

void ConversationModel::setHiddenPinReveal(bool reveal) {
    if (reveal == m_hiddenPinReveal) return;
    m_hiddenPinReveal = reveal;
    applyFilter();
}

void ConversationModel::setArchivedThreads(const QSet<QString>& ids) {
    if (sameStringSet(m_archivedIds, ids)) return;
    m_archivedIds = toStringSet(ids);
    applyFilter();
    if (!m_filteredIndices.isEmpty()) emit dataChanged(index(0), index(m_filteredIndices.size() - 1), {IsArchivedRole});
    emitUnreadChanged();
    emit filterChanged();
}

QString ConversationModel::previewTextFor(const ConversationItem& item) const {
    const QString draft = denseValue(m_drafts, item.id);
    if (!draft.isEmpty() && item.id != m_currentConvId)
        return (m_english ? QStringLiteral("[Draft] ") : QStringLiteral("[Bản nháp] ")) + flattenLineBreaks(draft);
    if (item.lastMessage.isEmpty()) return {};
    const QString prefixed = item.senderPrefix + item.lastMessage;
    return flattenLineBreaks(localizeNotice(prefixed, m_english));
}

void ConversationModel::setEnglish(bool english) {
    if (m_english == english) return;
    m_english = english;
    if (!m_filteredIndices.isEmpty()) emit dataChanged(index(0), index(m_filteredIndices.size() - 1), {PreviewTextRole});
}

void ConversationModel::setCurrentConversationId(const QString& id) {
    if (m_currentConvId == id) return;
    const QString previous = m_currentConvId;
    m_currentConvId = id;
    for (const QString& convId : {previous, id}) {
        const int row = filteredRow(convId);
        if (row >= 0) emit dataChanged(index(row), index(row), {PreviewTextRole});
    }
}

void ConversationModel::setSplitPriorityInbox(bool enabled) {
    if (enabled == m_splitPriorityInbox) return;
    m_splitPriorityInbox = enabled;
    if (!m_splitPriorityInbox && m_viewMode == QLatin1String("archived")) {
        m_viewMode = QStringLiteral("normal");
    }
    applyFilter();
    emitUnreadChanged();
    emit filterChanged();
}

void ConversationModel::setHideStrangers(bool on) {
    if (on == m_hideStrangers) return;
    m_hideStrangers = on;
    applyFilter();
    emit filterChanged();
}

void ConversationModel::setFriendContext(const QSet<QString>& friends, const QSet<QString>& officials,
                                         const QString& myUid, bool known) {
    if (sameStringSet(m_friendIds, friends) && sameStringSet(m_officialIds, officials)
        && myUid == m_myUid && known == m_friendsKnown) return;
    m_friendIds = toStringSet(friends);
    m_officialIds = toStringSet(officials);
    m_myUid = myUid;
    m_friendsKnown = known;
    if (m_hideStrangers || m_typeFilter == QLatin1String("stranger") || m_typeFilter == QLatin1String("friend")) {
        applyFilter();
    }
    if (!m_filteredIndices.isEmpty()) emit dataChanged(index(0), index(m_filteredIndices.size() - 1), {IsOfficialRole});
    emit filterChanged();
}

bool ConversationModel::isOfficialTitle(const ConversationItem& item, const QString& key) const {
    if (!m_friendIds.contains(item.id) && (key == QLatin1String("zalo") || key.startsWith(QLatin1String("zalo ")))) {
        return true;
    }
    return key == QLatin1String("zbusiness") || key == QLatin1String("zcloud") || key == QLatin1String("zalopay")
        || key == QLatin1String("thoi tiet") || key.contains(QLatin1String("medlatec"));
}

bool ConversationModel::isOfficialAccount(const ConversationItem& item) const {
    if (item.isGroup || item.id.isEmpty()) return false;
    return m_officialIds.contains(item.id) || isOfficialTitle(item, officialKey(item));
}

QString ConversationModel::officialKey(const ConversationItem& item) {
    return !item.foldedName.isEmpty() ? item.foldedName : foldForSearch(item.name).simplified();
}

bool ConversationModel::isOfficialConversation(const ConversationItem& item) const {
    return isOfficialAccount(item) && !isPersonalFolderKey(officialKey(item));
}

bool ConversationModel::isStrangerConversation(const ConversationItem& item) const {
    return !item.isGroup && strangerId(item.id, false) && !isOfficialConversation(item);
}

bool ConversationModel::isSystemOrOfficial(const ConversationItem& item) const {
    if (item.isGroup || item.id.isEmpty()) return false;
    if (m_officialIds.contains(item.id)) return true;
    const QString key = officialKey(item);
    return isPersonalFolderKey(key) || isOfficialTitle(item, key);
}

bool ConversationModel::strangerId(const QString& convId, bool isGroup) const {
    return m_friendsKnown && !isGroup && !convId.isEmpty() && !convId.startsWith(QLatin1Char('g'))
           && convId != QLatin1String("0") && convId != m_myUid && !m_friendIds.contains(convId)
           && !m_officialIds.contains(convId);
}

bool ConversationModel::isStranger(const QString& convId) const {
    const int i = indexOf(convId);
    return strangerId(convId, i >= 0 && m_allItems[i].isGroup);
}

void ConversationModel::applyLabels(const QHash<QString, QVariantMap>& labels) {
    m_labels.clear();
    m_labels.reserve(labels.size());
    for (auto it = labels.cbegin(); it != labels.cend(); ++it) {
        m_labels.insert(it.key(), LabelInfo{
            it->value(QStringLiteral("id")).toInt(),
            it->value(QStringLiteral("text")).toString(),
            it->value(QStringLiteral("color")).toString(),
        });
    }
    QVector<bool> changedAll(m_allItems.size(), false);
    for (int i = 0; i < m_allItems.size(); ++i) {
        ConversationItem& item = m_allItems[i];
        const auto it = m_labels.constFind(item.id);
        const int nextId = it != m_labels.cend() ? it->id : 0;
        const QString nextTag = it != m_labels.cend() ? it->text : QString();
        const QString nextColor = it != m_labels.cend() ? it->color : QString();
        if (item.labelId != nextId || item.tag != nextTag || item.tagColor != nextColor) {
            item.labelId = nextId;
            item.tag = nextTag;
            item.tagColor = nextColor;
            changedAll[i] = true;
        }
    }
    const QList<int> roles{TagRole, TagColorRole, LabelIdRole};
    forEachMarkedRun(
        m_filteredIndices.size(), [&](int row) { return changedAll.at(m_filteredIndices.at(row)); },
        [&](int first, int last) { emit dataChanged(index(first), index(last), roles); });
    if (m_labelFilter > 0) applyFilter();
}

void ConversationModel::setOnlineIds(const QSet<QString>& ids) {
    QVector<bool> changedAll(m_allItems.size(), false);
    for (int i = 0; i < m_allItems.size(); ++i) {
        ConversationItem& item = m_allItems[i];
        const bool online = !item.isGroup && ids.contains(item.id);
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

void ConversationModel::setOnline(const QString& convId, bool online) {
    const int i = indexOf(convId);
    if (i < 0 || m_allItems[i].isGroup || m_allItems[i].isOnline == online) return;
    m_allItems[i].isOnline = online;
    const int row = filteredRow(convId);
    if (row >= 0) emit dataChanged(index(row), index(row), {IsOnlineRole});
}

void ConversationModel::setTyping(const QString& convId, bool typing, const QString& typingName) {
    const int i = indexOf(convId);
    if (i < 0) return;
    const QString name = typing ? typingName : QString();
    const QString currentName = denseValue(m_typing, convId);
    if (m_allItems[i].isTyping == typing && currentName == name) return;
    m_allItems[i].isTyping = typing;
    if (name.isEmpty()) m_typing.erase(convId);
    else m_typing.insert_or_assign(convId, name);
    const int row = filteredRow(convId);
    if (row < 0) return;
    emit dataChanged(index(row), index(row), {IsTypingRole, TypingNameRole});
}

QString ConversationModel::adjacentId(const QString& convId, int delta) const {
    if (m_filteredIndices.isEmpty()) return {};
    const int row = filteredRow(convId);
    if (row < 0) return m_allItems[m_filteredIndices.first()].id;
    const int target = row + delta;
    if (target < 0 || target >= m_filteredIndices.size()) return {};
    return m_allItems[m_filteredIndices[target]].id;
}

int ConversationModel::rowOfConversation(const QString& convId) const {
    return filteredRow(convId);
}

QString ConversationModel::idAtRow(int row) const {
    if (row < 0 || row >= m_filteredIndices.size()) return {};
    return m_allItems.at(m_filteredIndices.at(row)).id;
}

QStringList ConversationModel::idsInRowRange(int firstRow, int lastRow) const {
    const int count = static_cast<int>(m_filteredIndices.size());
    const int lo = std::max(0, std::min(firstRow, lastRow));
    const int hi = std::min(count - 1, std::max(firstRow, lastRow));
    QStringList ids;
    for (int row = lo; row <= hi; ++row) ids << idAtRow(row);
    return ids;
}

QStringList ConversationModel::visibleUnreadIds() const {
    QStringList ids;
    for (int idx : m_filteredIndices) {
        const auto& item = m_allItems[idx];
        if (item.unreadCount > 0) ids << item.id;
    }
    return ids;
}

QStringList ConversationModel::pinnedIds() const {
    QStringList ids;
    for (int idx : m_filteredIndices) {
        const auto& item = m_allItems[idx];
        if (item.isPinned) ids << item.id;
    }
    return ids;
}

void ConversationModel::setDraft(const QString& convId, const QString& text) {
    const QString clean = text.trimmed().isEmpty() ? QString() : text;
    if (denseValue(m_drafts, convId) == clean) return;
    if (clean.isEmpty()) m_drafts.erase(convId);
    else m_drafts.insert_or_assign(convId, clean);
    const int row = filteredRow(convId);
    if (row >= 0) emit dataChanged(index(row), index(row), {DraftRole, PreviewTextRole});
}

void ConversationModel::setMemberThumbnails(const QString& convId, const std::array<MemberThumb, 4>& members, int count) {
    MemberAvatarGroup next;
    const int clamped = qBound(0, count, 4);
    next.count = static_cast<quint8>(clamped);
    for (int i = 0; i < clamped; ++i) next.items[size_t(i)] = members[size_t(i)];
    const auto it = m_memberAvatars.find(convId);
    if (next.count == 0) {
        if (it == m_memberAvatars.end()) return;
        m_memberAvatars.erase(it);
    } else {
        if (it != m_memberAvatars.end() && it->second == next) return;
        m_memberAvatars.insert_or_assign(convId, std::move(next));
    }
    const int row = filteredRow(convId);
    if (row >= 0) emit dataChanged(index(row), index(row), {MemberAvatarsRole});
    emit memberAvatarsChanged(convId);
}

void ConversationModel::setMemberAvatars(const QString& convId, const QVariantList& members) {
    std::array<MemberThumb, 4> packed{};
    const int count = qMin(4, int(members.size()));
    for (int i = 0; i < count; ++i) {
        const QVariantMap map = members.at(i).toMap();
        packed[size_t(i)] = MemberThumb{
            map.value(QStringLiteral("avatar")).toString(),
            map.value(QStringLiteral("name")).toString(),
        };
    }
    setMemberThumbnails(convId, packed, count);
}

QVariantList ConversationModel::memberAvatars(const QString& convId) const {
    const auto it = m_memberAvatars.find(convId);
    if (it == m_memberAvatars.end() || it->second.count == 0) return {};
    QVariantList out;
    out.reserve(it->second.count);
    for (quint8 i = 0; i < it->second.count; ++i) {
        const MemberThumb& t = it->second.items[i];
        out.append(QVariantMap{{QStringLiteral("avatar"), t.avatar}, {QStringLiteral("name"), t.name}});
    }
    return out;
}

void ConversationModel::clearDrafts() {
    if (m_drafts.empty()) return;
    m_drafts.clear();
    if (!m_filteredIndices.isEmpty()) emit dataChanged(index(0), index(m_filteredIndices.size() - 1), {DraftRole, PreviewTextRole});
}

void ConversationModel::updateLastMessage(const QString& convId, const QString& message, const QString& timeStr,
                                          const QString& senderPrefix, bool updatePrefix) {
    const int i = indexOf(convId);
    if (i < 0) return;
    auto& item = m_allItems[i];
    const bool sameMsg = item.lastMessage == message && item.timestampStr == timeStr;
    const bool samePrefix = !updatePrefix || item.senderPrefix == senderPrefix;
    if (sameMsg && samePrefix) return;
    QVector<int> roles;
    if (item.lastMessage != message) {
        item.lastMessage = message;
        roles << LastMessageRole;
    }
    if (item.timestampStr != timeStr) {
        item.timestampStr = timeStr;
        roles << TimestampRole;
    }
    if (updatePrefix && item.senderPrefix != senderPrefix) {
        item.senderPrefix = senderPrefix;
        roles << SenderPrefixRole;
    }
    if (roles.contains(LastMessageRole) || roles.contains(SenderPrefixRole)) roles << PreviewTextRole;
    applyFilterFor(convId, roles);
}

void ConversationModel::clearUnread(const QString& convId) {
    const int i = indexOf(convId);
    if (i < 0 || (m_allItems[i].unreadCount == 0 && !m_allItems[i].hasUnreadMention)) return;
    QVector<int> roles;
    if (m_allItems[i].unreadCount != 0) {
        m_allItems[i].unreadCount = 0;
        roles << UnreadCountRole;
    }
    if (m_allItems[i].hasUnreadMention) {
        m_allItems[i].hasUnreadMention = false;
        roles << HasUnreadMentionRole;
    }
    applyFilterFor(convId, roles);
    emitUnreadChanged();
}

void ConversationModel::setUnreadCount(const QString& convId, int count) {
    const int i = indexOf(convId);
    if (i < 0) return;
    auto& item = m_allItems[i];
    const int clamped = qMax(0, count);
    const bool mentionCleared = clamped == 0 && item.hasUnreadMention;
    if (clamped == 0) item.hasUnreadMention = false;
    if (item.unreadCount == clamped && !mentionCleared) return;
    QVector<int> roles;
    if (item.unreadCount != clamped) {
        item.unreadCount = clamped;
        roles << UnreadCountRole;
    }
    if (mentionCleared) roles << HasUnreadMentionRole;
    applyFilterFor(convId, roles);
    emitUnreadChanged();
}

void ConversationModel::removeConversation(const QString& convId) {
    const int i = indexOf(convId);
    if (i < 0) return;
    const int row = filteredRow(convId);
    if (row >= 0) {
        beginRemoveRows(QModelIndex(), row, row);
        m_filteredRow.erase(convId);
        m_filteredIndices.removeAt(row);
        for (int& idx : m_filteredIndices) {
            if (idx > i) --idx;
        }
        m_allItems.remove(i);
        reindex();
        reindexFilteredRows(row, m_filteredIndices.size() - 1);
        endRemoveRows();
    } else {
        for (int& idx : m_filteredIndices) {
            if (idx > i) --idx;
        }
        m_allItems.remove(i);
        reindex();
    }
    m_pendingFilterIds.erase(convId);
    m_typing.erase(convId);
    m_drafts.erase(convId);
    m_memberAvatars.erase(convId);
    emitUnreadChanged();
}

int ConversationModel::totalUnreadCount() const {
    int total = 0;
    for (const auto& item : m_allItems) {
        if (!m_hiddenIds.contains(item.id)) total += item.unreadCount;
    }
    return total;
}

int ConversationModel::archivedUnreadCount() const {
    if (!m_splitPriorityInbox) return 0;
    int total = 0;
    for (const auto& item : m_allItems) {
        if (!m_hiddenIds.contains(item.id) && m_archivedIds.contains(item.id)) {
            total += item.unreadCount;
        }
    }
    return total;
}

bool ConversationModel::allUnreadMuted() const {
    bool anyUnread = false;
    for (const auto& item : m_allItems) {
        if (item.unreadCount <= 0 || m_hiddenIds.contains(item.id)) continue;
        if (!item.isMuted) return false;
        anyUnread = true;
    }
    return anyUnread;
}

bool ConversationModel::hasAnyUnreadMention() const {
    for (const auto& item : m_allItems) {
        if (item.unreadCount > 0 && item.hasUnreadMention && !m_hiddenIds.contains(item.id)) return true;
    }
    return false;
}

void ConversationModel::trimMemory() {
    StringMap<QString>{}.swap(m_foldCache);
}

void ConversationModel::clearAll() {
    beginResetModel();
    m_allItems.clear();
    m_filteredIndices.clear();
    m_index.clear();
    m_filteredRow.clear();
    m_foldCache.clear();
    m_drafts.clear();
    m_typing.clear();
    m_memberAvatars.clear();
    m_hiddenIds.clear();
    m_hiddenPinReveal = false;
    m_archivedIds.clear();
    m_splitPriorityInbox = true;
    m_friendsKnown = false;
    m_friendIds.clear();
    m_officialIds.clear();
    m_myUid.clear();
    m_labels.clear();
    m_activeCategory = QStringLiteral("priority");
    m_searchQuery.clear();
    m_searchTerms.clear();
    m_labelFilter = 0;
    m_typeFilter = QStringLiteral("all");
    m_viewMode = QStringLiteral("normal");
    m_batchDepth = 0;
    m_filterDirty = false;
    m_pendingFilterIds.clear();
    m_resetPending = false;
    m_unreadDirty = false;
    endResetModel();
    emit filterChanged();
    emit unreadCountChanged(0, false, false);
}

qint64 ConversationModel::lastTsOf(const QString& convId) const {
    const int i = indexOf(convId);
    return i >= 0 ? m_allItems[i].lastTs : 0;
}

void ConversationModel::replaceLastTs(const QString& convId, qint64 from, qint64 to) {
    const int i = indexOf(convId);
    if (i < 0 || from <= 0 || from == to || m_allItems[i].lastTs != from) return;
    m_allItems[i].lastTs = to;
    applyFilterFor(convId, {LastTsRole});
}

}

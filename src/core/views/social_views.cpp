#include "views/social_views.h"

#include <QSet>

#include <algorithm>
#include <functional>
#include <iterator>
#include <utility>

#include "models/list_diff.h"
#include "base/text_fold.h"

namespace Zalos::Core::Views {

namespace {

template <typename T>
void syncRows(PooledList<T>& items, QObject* owner, const QVariantList& rows) {
    items.resize(owner, rows.size());
    for (qsizetype i = 0; i < rows.size(); ++i) items[i]->apply(rows.at(i).toMap());
}

}

SocialMemberView::SocialMemberView(QObject* parent) : QObject(parent) {}

void SocialMemberView::apply(const QVariantMap& map) {
    m_id = map.value(QStringLiteral("id")).toString();
    m_name = map.value(QStringLiteral("name")).toString();
    m_avatar = map.value(QStringLiteral("avatar")).toString();
    m_foldedName = map.contains(QStringLiteral("foldedName"))
                       ? map.value(QStringLiteral("foldedName")).toString()
                       : foldForSearch(m_name);
    m_isMe = map.value(QStringLiteral("isMe")).toBool();
    emit changed();
}

SocialUserView::SocialUserView(QObject* parent) : QObject(parent) {}

void SocialUserView::apply(const QVariantMap& map) {
    const QVariant key = map.contains(QStringLiteral("uid")) ? map.value(QStringLiteral("uid"))
                                                             : map.value(QStringLiteral("id"));
    m_uid = key.toString();
    m_name = map.value(QStringLiteral("name")).toString();
    m_avatar = map.value(QStringLiteral("avatar")).toString();
    m_message = map.value(QStringLiteral("message")).toString();
    m_isSent = map.value(QStringLiteral("isSent")).toBool();
    m_isFriend = map.value(QStringLiteral("isFriend")).toBool();
    m_subtitle = map.value(QStringLiteral("subtitle")).toString();
    emit changed();
}

void SocialUserView::clear() {
    apply(QVariantMap());
}

GroupInviteView::GroupInviteView(QObject* parent) : QObject(parent) {}

void GroupInviteView::apply(const QVariantMap& map) {
    m_groupId = map.value(QStringLiteral("groupId")).toString();
    m_name = map.value(QStringLiteral("name")).toString();
    m_avatar = map.value(QStringLiteral("avatar")).toString();
    m_inviterName = map.value(QStringLiteral("inviterName")).toString();
    m_memberCount = map.value(QStringLiteral("memberCount")).toInt();
    emit changed();
}

GroupPreviewView::GroupPreviewView(QObject* parent) : QObject(parent) {}

void GroupPreviewView::apply(const QVariantMap& map) {
    m_groupId = map.value(QStringLiteral("groupId")).toString();
    m_link = map.value(QStringLiteral("link")).toString();
    m_loading = map.value(QStringLiteral("loading")).toBool();
    m_error = map.value(QStringLiteral("error")).toString();
    m_avatar = map.value(QStringLiteral("avatar")).toString();
    m_name = map.value(QStringLiteral("name")).toString();
    m_totalMember = map.value(QStringLiteral("totalMember")).toInt();
    m_desc = map.value(QStringLiteral("desc")).toString();
    m_needsApproval = map.value(QStringLiteral("needsApproval")).toBool();
    m_isMember = map.value(QStringLiteral("isMember")).toBool();
    m_joining = map.value(QStringLiteral("joining")).toBool();
    syncRows(m_members, this, map.value(QStringLiteral("members")).toList());
    emit changed();
}

QQmlListProperty<SocialMemberView> GroupPreviewView::members() {
    return m_members.qmlProperty(this);
}

void GroupPreviewView::shrinkPools() {
    m_members.shrink();
}

GroupSettingsView::GroupSettingsView(QObject* parent) : QObject(parent) {}

void GroupSettingsView::apply(const QVariantMap& map) {
    m_settings = map;
    m_known = !map.isEmpty();
    emit changed();
}

bool GroupSettingsView::flag(const QString& key) const {
    const QVariant value = m_settings.value(key);
    return value.typeId() == QMetaType::Bool && value.toBool();
}

IdSet::IdSet(QObject* parent) : QObject(parent) {}

void IdSet::add(const QString& id) {
    if (m_ids.contains(id)) return;
    m_ids.append(id);
    emit changed();
}

void IdSet::remove(const QString& id) {
    if (m_ids.removeAll(id) > 0) emit changed();
}

void IdSet::toggle(const QString& id) {
    if (m_ids.contains(id)) remove(id);
    else add(id);
}

void IdSet::clear() {
    if (m_ids.isEmpty()) return;
    m_ids.clear();
    emit changed();
}

void IdSet::replace(const QStringList& ids) {
    m_ids.clear();
    for (const QString& id : ids) {
        if (!m_ids.contains(id)) m_ids.append(id);
    }
    emit changed();
}

MemberRoster::MemberRoster(QObject* parent) : QObject(parent) {}

QQmlListProperty<SocialMemberView> MemberRoster::all() {
    return m_all.qmlProperty(this);
}

QQmlListProperty<SocialMemberView> MemberRoster::shown() {
    return qmlListProperty(this, &m_shown);
}

void MemberRoster::setAll(const QVariantList& rows) {
    QVariantList kept;
    kept.reserve(rows.size());
    for (const QVariant& row : rows) {
        const QVariantMap map = row.toMap();
        if (map.value(QStringLiteral("id")).toString().isEmpty() || map.value(QStringLiteral("isMe")).toBool()) continue;
        kept.append(map);
    }
    syncRows(m_all, this, kept);
    m_shown = m_all.active;
    emit changed();
}

void MemberRoster::setShown(const QVariantList& rows) {
    syncRows(m_extra, this, rows);
    m_shown = m_extra.active;
    emit changed();
}

void MemberRoster::showAll() {
    m_shown = m_all.active;
    emit changed();
}

void MemberRoster::filterByName(const QString& query) {
    const QString needle = foldForSearch(query.trimmed());
    if (needle.isEmpty()) {
        m_shown = m_all.active;
    } else {
        m_shown.clear();
        for (SocialMemberView* member : std::as_const(m_all.active)) {
            if (member->foldedName().contains(needle)) m_shown.append(member);
        }
    }
    emit changed();
}

QStringList MemberRoster::ids() const {
    QStringList out;
    out.reserve(m_all.size());
    for (const SocialMemberView* member : m_all.active) out.append(member->id());
    return out;
}

QStringList MemberRoster::present(const QStringList& wanted) const {
    const QStringList listed = ids();
    const QSet<QString> known(listed.cbegin(), listed.cend());
    QStringList out;
    std::ranges::copy_if(wanted, std::back_inserter(out), [&known](const QString& id) { return known.contains(id); });
    return out;
}

SocialViews::SocialViews(QObject* parent)
    : QObject(parent),
      m_friendRecommendations(new LocalPeopleModel(this)),
      m_groupPending(new LocalPeopleModel(this)),
      m_groupBlocked(new LocalPeopleModel(this)),
      m_groupPreview(new GroupPreviewView(this)),
      m_groupSettings(new GroupSettingsView(this)) {}

QQmlListProperty<SocialUserView> SocialViews::sentRequests() {
    return m_sentRequests.qmlProperty(this);
}

QQmlListProperty<GroupInviteView> SocialViews::groupInvites() {
    return m_groupInvites.qmlProperty(this);
}

void SocialViews::setSentRequests(const QVariantList& rows) {
    syncRows(m_sentRequests, this, rows);
    emit sentRequestsChanged();
}

void SocialViews::setGroupInvites(const QVariantList& rows) {
    syncRows(m_groupInvites, this, rows);
    emit groupInvitesChanged();
}

void SocialViews::setFriendRecommendations(const QVariantList& rows) {
    m_friendRecommendations->setRows(rows);
}

void SocialViews::setGroupPending(const QVariantList& rows) {
    m_groupPending->setRows(rows);
}

void SocialViews::setGroupBlocked(const QVariantList& rows) {
    m_groupBlocked->setRows(rows);
}

QString SocialViews::phoneDigits(const QString& text) {
    QString out;
    for (const QChar ch : text) {
        if ((ch >= QLatin1Char('0') && ch <= QLatin1Char('9')) || ch == QLatin1Char('+')) out.append(ch);
    }
    return out;
}

int SocialViews::phoneDigitCount(const QString& text) {
    int count = 0;
    for (const QChar ch : text) {
        if (ch >= QLatin1Char('0') && ch <= QLatin1Char('9')) ++count;
    }
    return count;
}

bool SocialViews::looksLikePhone(const QString& text) {
    const QString trimmed = text.trimmed();
    if (trimmed.isEmpty() || trimmed.size() > 25) return false;
    int digits = 0;
    for (const QChar ch : trimmed) {
        if (ch >= QLatin1Char('0') && ch <= QLatin1Char('9')) {
            ++digits;
            continue;
        }
        if (ch == QLatin1Char('+') || ch == QLatin1Char('-') || ch == QLatin1Char('.')
            || ch == QLatin1Char('(') || ch == QLatin1Char(')') || ch.isSpace()) {
            continue;
        }
        return false;
    }
    return digits >= 9 && digits <= 15;
}

QString SocialViews::formatPhone(const QString& raw) const {
    QString digits;
    digits.reserve(raw.size());
    for (const QChar ch : raw) {
        if (ch >= QLatin1Char('0') && ch <= QLatin1Char('9')) digits.append(ch);
    }
    if (digits.isEmpty()) return raw;
    QString prefix;
    QString national = digits;
    if (digits.startsWith(QLatin1String("84"))) {
        prefix = QStringLiteral("+84 ");
        national = digits.mid(2);
    } else if (digits.startsWith(QLatin1Char('0'))) {
        prefix = QStringLiteral("0");
        national = digits.mid(1);
    }
    QString grouped;
    const qsizetype nationalLen = national.size();
    grouped.reserve(nationalLen + nationalLen / 3);
    for (qsizetype j = 0; j < nationalLen; ++j) {
        if (j > 0 && (nationalLen - j) % 3 == 0) grouped.append(QLatin1Char(' '));
        grouped.append(national.at(j));
    }
    return prefix + grouped;
}

QString SocialViews::normalizeUsernameQuery(const QString& text) {
    QString out = text.trimmed();
    while (out.startsWith(QLatin1Char('@'))) out.remove(0, 1);
    return out.trimmed();
}

void SocialViews::setGroupPreview(const QVariantMap& map) {
    m_groupPreview->apply(map);
}

void SocialViews::setGroupSettings(const QVariantMap& map) {
    m_groupSettings->apply(map);
}

void SocialViews::shrinkPools() {
    m_sentRequests.shrink();
    m_groupInvites.shrink();
    if (m_groupPreview) m_groupPreview->shrinkPools();
}

NameFilterProxyModel::NameFilterProxyModel(QObject* parent) : QSortFilterProxyModel(parent) {
    setDynamicSortFilter(true);
    connect(this, &QAbstractItemModel::rowsInserted, this, &NameFilterProxyModel::syncCount);
    connect(this, &QAbstractItemModel::rowsRemoved, this, &NameFilterProxyModel::syncCount);
    connect(this, &QAbstractItemModel::modelReset, this, &NameFilterProxyModel::syncCount);
    connect(this, &QAbstractItemModel::layoutChanged, this, &NameFilterProxyModel::syncCount);
    connect(this, &QAbstractProxyModel::sourceModelChanged, this, [this]() {
        refreshRoleIds();
        syncCount();
    });
}

void NameFilterProxyModel::setQuery(const QString& query) {
    const QString folded = foldForSearch(query.trimmed());
    if (m_query == query && m_foldedQuery == folded) return;
    const bool filterChanged = (m_foldedQuery != folded);
    m_query = query;
    if (filterChanged) {
#if QT_VERSION >= QT_VERSION_CHECK(6, 10, 0)
        beginFilterChange();
        m_foldedQuery = folded;
        m_terms = foldTerms(query.trimmed());
        endFilterChange(QSortFilterProxyModel::Direction::Rows);
#else
        m_foldedQuery = folded;
        m_terms = foldTerms(query.trimmed());
        invalidateFilter();
#endif
        syncCount();
    }
    emit queryChanged();
}

bool NameFilterProxyModel::filterAcceptsRow(int sourceRow, const QModelIndex& sourceParent) const {
    if (sourceParent.isValid()) return false;
    if (m_foldedQuery.isEmpty()) return true;
    if (!sourceModel()) return false;
    const QModelIndex idx = sourceModel()->index(sourceRow, 0, sourceParent);
    const QString name = m_foldedNameRole >= 0
                             ? sourceModel()->data(idx, m_foldedNameRole).toString()
                             : foldForSearch(sourceModel()->data(idx, m_nameRole).toString());
    if (!m_matchAllTerms) return name.contains(m_foldedQuery);
    return m_terms.isEmpty() || containsAllTerms(name, m_terms);
}

void NameFilterProxyModel::refreshRoleIds() {
    m_foldedNameRole = -1;
    m_nameRole = Qt::DisplayRole;
    if (!sourceModel()) return;
    const QHash<int, QByteArray> names = sourceModel()->roleNames();
    m_foldedNameRole = names.key(QByteArrayLiteral("foldedName"), -1);
    if (m_foldedNameRole < 0) {
        m_nameRole = names.key(QByteArrayLiteral("name"), -1);
        if (m_nameRole < 0) m_nameRole = names.key(QByteArrayLiteral("convName"), -1);
        if (m_nameRole < 0) m_nameRole = names.key(QByteArrayLiteral("groupName"), Qt::DisplayRole);
    }
}

void NameFilterProxyModel::syncCount() {
    const int current = rowCount();
    if (m_count == current) return;
    m_count = current;
    emit countChanged();
}

RowLimitProxyModel::RowLimitProxyModel(QObject* parent) : QSortFilterProxyModel(parent) {
    setDynamicSortFilter(true);
    connect(this, &QAbstractItemModel::rowsInserted, this, &RowLimitProxyModel::syncCount);
    connect(this, &QAbstractItemModel::rowsRemoved, this, &RowLimitProxyModel::syncCount);
    connect(this, &QAbstractItemModel::modelReset, this, &RowLimitProxyModel::syncCount);
    connect(this, &QAbstractItemModel::layoutChanged, this, &RowLimitProxyModel::syncCount);
    connect(this, &QAbstractProxyModel::sourceModelChanged, this, &RowLimitProxyModel::syncCount);
}

void RowLimitProxyModel::setMaxRows(int maxRows) {
    const int clamped = maxRows < 0 ? 0 : maxRows;
    if (m_maxRows == clamped) return;
#if QT_VERSION >= QT_VERSION_CHECK(6, 10, 0)
    beginFilterChange();
    m_maxRows = clamped;
    endFilterChange(QSortFilterProxyModel::Direction::Rows);
#else
    m_maxRows = clamped;
    invalidateFilter();
#endif
    syncCount();
    emit maxRowsChanged();
}

void RowLimitProxyModel::refilter() {
#if QT_VERSION >= QT_VERSION_CHECK(6, 10, 0)
    beginFilterChange();
    endFilterChange(QSortFilterProxyModel::Direction::Rows);
#else
    invalidateFilter();
#endif
    syncCount();
}

bool RowLimitProxyModel::filterAcceptsRow(int sourceRow, const QModelIndex& sourceParent) const {
    if (sourceParent.isValid()) return false;
    return m_maxRows <= 0 || sourceRow < m_maxRows;
}

void RowLimitProxyModel::syncCount() {
    const int current = rowCount();
    if (m_count == current) return;
    m_count = current;
    emit countChanged();
}

LabelCandidateModel::LabelCandidateModel(QObject* parent)
    : RowListModel(parent),
      m_filtered(new NameFilterProxyModel(this)) {
    m_filtered->setSourceModel(this);
}

std::span<const Models::RowColumn> LabelCandidateModel::columns() const {
    static constexpr Models::RowColumn kColumns[] = {
        Models::column<&Entry::id>("convId"),
        Models::column<&Entry::name>("convName"),
        Models::column<&Entry::avatar>("convAvatar"),
        Models::column<&Entry::isGroup>("convIsGroup"),
        Models::column<&Entry::labelId>("labelId"),
        Models::column<&Entry::foldedName>("foldedName"),
    };
    return kColumns;
}

void LabelCandidateModel::setRows(const QVariantList& rows) {
    QList<Entry> next;
    next.reserve(rows.size());
    for (const QVariant& item : rows) {
        const QVariantMap map = item.toMap();
        Entry entry;
        entry.id = map.value(QStringLiteral("id")).toString();
        entry.name = map.value(QStringLiteral("name")).toString();
        entry.avatar = map.value(QStringLiteral("avatar")).toString();
        entry.isGroup = map.value(QStringLiteral("isGroup")).toBool();
        entry.labelId = map.value(QStringLiteral("labelId")).toInt();
        entry.foldedName = foldForSearch(entry.name);
        next.append(std::move(entry));
    }
    applyRows(m_rows, std::move(next));
}

void LabelCandidateModel::clear() {
    setRows({});
}

QStringList LabelCandidateModel::idsForLabel(int labelId) const {
    QStringList out;
    if (labelId <= 0) return out;
    for (const Entry& row : m_rows) {
        if (row.labelId == labelId && !row.id.isEmpty()) out.append(row.id);
    }
    return out;
}

ForwardTargetModel::ForwardTargetModel(QObject* parent)
    : RowListModel(parent),
      m_filtered(new NameFilterProxyModel(this)) {
    m_filtered->setMatchAllTerms(true);
    m_filtered->setSourceModel(this);
}

std::span<const Models::RowColumn> ForwardTargetModel::columns() const {
    static constexpr Models::RowColumn kColumns[] = {
        Models::column<&Entry::id>("convId"),
        Models::column<&Entry::name>("convName"),
        Models::column<&Entry::avatar>("convAvatar"),
        Models::column<&Entry::isGroup>("convIsGroup"),
        Models::column<&Entry::memberCount>("convMemberCount"),
        Models::column<&Entry::memberAvatars>("convMemberAvatars"),
        Models::column<&Entry::lastMessage>("convLastMessage"),
        Models::column<&Entry::foldedName>("foldedName"),
    };
    return kColumns;
}

void ForwardTargetModel::setRows(const QVariantList& rows) {
    m_stale = false;
    QList<Entry> next;
    next.reserve(rows.size());
    for (const QVariant& item : rows) {
        const QVariantMap map = item.toMap();
        Entry entry;
        entry.id = map.value(QStringLiteral("id")).toString();
        entry.name = map.value(QStringLiteral("name")).toString();
        entry.avatar = map.value(QStringLiteral("avatarUrl")).toString();
        entry.isGroup = map.value(QStringLiteral("isGroup")).toBool();
        entry.memberCount = map.value(QStringLiteral("memberCount")).toInt();
        entry.memberAvatars = map.value(QStringLiteral("memberAvatars")).toList();
        entry.lastMessage = map.value(QStringLiteral("lastMessage")).toString();
        entry.foldedName = map.contains(QStringLiteral("foldedName"))
                               ? map.value(QStringLiteral("foldedName")).toString()
                               : foldForSearch(entry.name);
        next.append(std::move(entry));
    }
    applyRows(m_rows, std::move(next));
}

void ForwardTargetModel::clear() {
    setRows({});
}

void ForwardTargetModel::watch(QAbstractItemModel* source) {
    if (!source) return;
    connect(source, &QAbstractItemModel::rowsInserted, this, &ForwardTargetModel::markStale, Qt::UniqueConnection);
    connect(source, &QAbstractItemModel::rowsRemoved, this, &ForwardTargetModel::markStale, Qt::UniqueConnection);
    connect(source, &QAbstractItemModel::rowsMoved, this, &ForwardTargetModel::markStale, Qt::UniqueConnection);
    connect(source, &QAbstractItemModel::dataChanged, this, &ForwardTargetModel::markStale, Qt::UniqueConnection);
    connect(source, &QAbstractItemModel::layoutChanged, this, &ForwardTargetModel::markStale, Qt::UniqueConnection);
    connect(source, &QAbstractItemModel::modelReset, this, &ForwardTargetModel::markStale, Qt::UniqueConnection);
}

GroupInviteModel::GroupInviteModel(QObject* parent)
    : RowListModel(parent),
      m_filtered(new NameFilterProxyModel(this)) {
    m_filtered->setSourceModel(this);
}

std::span<const Models::RowColumn> GroupInviteModel::columns() const {
    static constexpr Models::RowColumn kColumns[] = {
        Models::column<&Entry::id>("groupId"),
        Models::column<&Entry::name>("groupName"),
        Models::column<&Entry::avatar>("groupAvatar"),
        Models::column<&Entry::memberCount>("groupMemberCount"),
        Models::column<&Entry::isMember>("groupIsMember"),
        Models::column<&Entry::foldedName>("foldedName"),
    };
    return kColumns;
}

void GroupInviteModel::setRows(const QVariantList& rows) {
    QList<Entry> next;
    next.reserve(rows.size());
    for (const QVariant& item : rows) {
        const QVariantMap map = item.toMap();
        Entry entry;
        entry.id = map.value(QStringLiteral("id")).toString();
        entry.name = map.value(QStringLiteral("name")).toString();
        entry.avatar = map.value(QStringLiteral("avatar")).toString();
        entry.memberCount = map.value(QStringLiteral("memberCount")).toInt();
        entry.isMember = map.value(QStringLiteral("isMember")).toBool();
        entry.foldedName = foldForSearch(entry.name);
        next.append(std::move(entry));
    }
    applyRows(m_rows, std::move(next));
}

void GroupInviteModel::clear() {
    setRows({});
}

LocalPeopleModel::LocalPeopleModel(QObject* parent) : RowListModel(parent) {}

std::span<const Models::RowColumn> LocalPeopleModel::columns() const {
    static constexpr Models::RowColumn kColumns[] = {
        Models::column<&Entry::id>("uid"),
        Models::column<&Entry::name>("name"),
        Models::column<&Entry::avatar>("avatar"),
        Models::column<&Entry::isFriend>("isFriend"),
        Models::column<&Entry::subtitle>("subtitle"),
        Models::column<&Entry::isSent>("isSent"),
    };
    return kColumns;
}

void LocalPeopleModel::setRows(const QVariantList& rows) {
    QList<Entry> next;
    next.reserve(rows.size());
    for (const QVariant& item : rows) {
        const QVariantMap map = item.toMap();
        Entry entry;
        entry.id = map.contains(QStringLiteral("uid"))
                       ? map.value(QStringLiteral("uid")).toString()
                       : map.value(QStringLiteral("id")).toString();
        entry.name = map.value(QStringLiteral("name")).toString();
        entry.avatar = map.value(QStringLiteral("avatar")).toString();
        entry.isFriend = map.value(QStringLiteral("isFriend")).toBool();
        entry.subtitle = map.value(QStringLiteral("subtitle")).toString();
        entry.isSent = map.value(QStringLiteral("isSent")).toBool();
        next.append(std::move(entry));
    }
    applyRows(m_rows, std::move(next));
}

void LocalPeopleModel::clear() {
    setRows({});
}

ProfileGroupModel::ProfileGroupModel(QObject* parent)
    : RowListModel(parent),
      m_limited(new RowLimitProxyModel(this)) {
    m_limited->setSourceModel(this);
    connect(m_limited, &RowLimitProxyModel::maxRowsChanged, this, &ProfileGroupModel::maxRowsChanged);
}

std::span<const Models::RowColumn> ProfileGroupModel::columns() const {
    static constexpr Models::RowColumn kColumns[] = {
        Models::column<&Entry::id>("groupId"),
        Models::column<&Entry::name>("groupName"),
        Models::column<&Entry::avatar>("groupAvatar"),
        Models::column<&Entry::memberCount>("groupMemberCount"),
    };
    return kColumns;
}

QVariantList ProfileGroupModel::rows() const {
    QVariantList out;
    out.reserve(m_rows.size());
    for (const Entry& e : m_rows) {
        out.append(QVariantMap{
            {QStringLiteral("id"), e.id},
            {QStringLiteral("name"), e.name},
            {QStringLiteral("avatar"), e.avatar},
            {QStringLiteral("memberCount"), e.memberCount},
        });
    }
    return out;
}

void ProfileGroupModel::setRows(const QVariantList& rows) {
    QList<Entry> next;
    next.reserve(rows.size());
    for (const QVariant& item : rows) {
        const QVariantMap map = item.toMap();
        Entry entry;
        entry.id = map.value(QStringLiteral("id")).toString();
        entry.name = map.value(QStringLiteral("name")).toString();
        entry.avatar = map.value(QStringLiteral("avatar")).toString();
        entry.memberCount = map.value(QStringLiteral("memberCount")).toInt();
        next.append(std::move(entry));
    }
    if (m_rows == next) return;
    const bool incremental = applyRows(m_rows, std::move(next));
    if (incremental && m_limited->maxRows() > 0) m_limited->refilter();
    emit rowsChanged();
}

int ProfileGroupModel::maxRows() const {
    return m_limited->maxRows();
}

void ProfileGroupModel::setMaxRows(int maxRows) {
    m_limited->setMaxRows(maxRows);
}

AvatarHistoryModel::AvatarHistoryModel(QObject* parent) : RowListModel(parent) {}

std::span<const Models::RowColumn> AvatarHistoryModel::columns() const {
    static constexpr Models::RowColumn kColumns[] = {
        Models::column<&Entry::id>("photoId"),
        Models::column<&Entry::thumb>("thumb"),
        Models::column<&Entry::url>("url"),
    };
    return kColumns;
}

QVariantList AvatarHistoryModel::rows() const {
    QVariantList out;
    out.reserve(m_rows.size());
    for (const Entry& e : m_rows) {
        out.append(QVariantMap{
            {QStringLiteral("photoId"), e.id},
            {QStringLiteral("thumb"), e.thumb},
            {QStringLiteral("url"), e.url},
        });
    }
    return out;
}

void AvatarHistoryModel::setRows(const QVariantList& rows) {
    QList<Entry> next;
    next.reserve(rows.size());
    for (const QVariant& item : rows) {
        const QVariantMap map = item.toMap();
        Entry entry;
        entry.id = map.value(QStringLiteral("photoId")).toString();
        entry.thumb = map.value(QStringLiteral("thumb")).toString();
        entry.url = map.value(QStringLiteral("url")).toString();
        next.append(std::move(entry));
    }
    if (m_rows == next) return;
    applyRows(m_rows, std::move(next));
    emit rowsChanged();
}

}

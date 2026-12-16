#include "views/social_views.h"

#include <functional>
#include <utility>

#include "models/list_diff.h"
#include "models/text_fold.h"

namespace Zalos::Core::Views {

namespace {

template <typename T>
qsizetype countOf(QQmlListProperty<T>* property) {
    return static_cast<QList<T*>*>(property->data)->size();
}

template <typename T>
T* itemOf(QQmlListProperty<T>* property, qsizetype index) {
    return static_cast<QList<T*>*>(property->data)->at(index);
}

template <typename T>
QQmlListProperty<T> listOf(QObject* owner, QList<T*>* items) {
    return QQmlListProperty<T>(owner, items, &countOf<T>, &itemOf<T>);
}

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
                       : Models::foldForSearch(m_name);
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

bool SocialUserView::load(const QVariant& profile) {
    apply(profile.toMap());
    return !m_uid.isEmpty();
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

ForwardTargetView::ForwardTargetView(QObject* parent) : QObject(parent) {}

void ForwardTargetView::apply(const QVariantMap& map) {
    m_id = map.value(QStringLiteral("id")).toString();
    m_name = map.value(QStringLiteral("name")).toString();
    m_avatarUrl = map.value(QStringLiteral("avatarUrl")).toString();
    m_isGroup = map.value(QStringLiteral("isGroup")).toBool();
    m_memberCount = map.value(QStringLiteral("memberCount")).toInt();
    m_lastMessage = map.value(QStringLiteral("lastMessage")).toString();
    m_memberAvatars = map.value(QStringLiteral("memberAvatars")).toList();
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
    return listOf(this, &m_shown);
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
    const QString needle = Models::foldForSearch(query.trimmed());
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

SocialViews::SocialViews(QObject* parent)
    : QObject(parent),
      m_groupPreview(new GroupPreviewView(this)),
      m_groupSettings(new GroupSettingsView(this)) {}

QQmlListProperty<SocialUserView> SocialViews::sentRequests() {
    return m_sentRequests.qmlProperty(this);
}

QQmlListProperty<GroupInviteView> SocialViews::groupInvites() {
    return m_groupInvites.qmlProperty(this);
}

QQmlListProperty<SocialUserView> SocialViews::friendRecommendations() {
    return m_friendRecommendations.qmlProperty(this);
}

QQmlListProperty<SocialMemberView> SocialViews::groupPending() {
    return m_groupPending.qmlProperty(this);
}

QQmlListProperty<SocialMemberView> SocialViews::groupBlocked() {
    return m_groupBlocked.qmlProperty(this);
}

QQmlListProperty<ForwardTargetView> SocialViews::forwardTargets() {
    return m_forwardTargets.qmlProperty(this);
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
    syncRows(m_friendRecommendations, this, rows);
    emit friendRecommendationsChanged();
}

void SocialViews::setGroupPending(const QVariantList& rows) {
    syncRows(m_groupPending, this, rows);
    emit groupPendingChanged();
}

void SocialViews::setGroupBlocked(const QVariantList& rows) {
    syncRows(m_groupBlocked, this, rows);
    emit groupBlockedChanged();
}

QString SocialViews::phoneDigits(const QString& text) const {
    QString out;
    for (const QChar ch : text) {
        if ((ch >= QLatin1Char('0') && ch <= QLatin1Char('9')) || ch == QLatin1Char('+')) out.append(ch);
    }
    return out;
}

int SocialViews::phoneDigitCount(const QString& text) const {
    int count = 0;
    for (const QChar ch : text) {
        if (ch >= QLatin1Char('0') && ch <= QLatin1Char('9')) ++count;
    }
    return count;
}

bool SocialViews::looksLikePhone(const QString& text) const {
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

QString SocialViews::normalizeUsernameQuery(const QString& text) const {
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

void SocialViews::setForwardTargets(const QVariantList& rows) {
    syncRows(m_forwardTargets, this, rows);
    emit forwardTargetsChanged();
}

struct ModelDiff {
    template <typename Model, typename Entry, typename DiffFn>
    static bool apply(Model* model, QList<Entry>& cur, QList<Entry> next, DiffFn diffRoles) {
        if (cur.isEmpty() && next.isEmpty()) return false;
        const qsizetype prevCount = cur.size();
        bool usedReset = false;
        Models::ListDiffOps<Entry> ops;
        ops.reset = [model, &cur, &usedReset](QList<Entry>&& value) {
            usedReset = true;
            model->beginResetModel();
            cur = std::move(value);
            model->endResetModel();
        };
        ops.removeRows = [model](int first, int last, const std::function<void()>& mutate) {
            model->beginRemoveRows(QModelIndex(), first, last);
            mutate();
            model->endRemoveRows();
        };
        ops.moveRow = [model](int from, int to, const std::function<void()>& mutate) {
            model->beginMoveRows(QModelIndex(), from, from, QModelIndex(), to);
            mutate();
            model->endMoveRows();
        };
        ops.insertRows = [model](int first, int last, const std::function<void()>& mutate) {
            model->beginInsertRows(QModelIndex(), first, last);
            mutate();
            model->endInsertRows();
        };
        ops.changed = [model](int row, const QList<int>& roles) {
            emit model->dataChanged(model->index(row), model->index(row), roles);
        };
        Models::applyKeyedListDiff(cur, std::move(next), diffRoles, ops);
        if (cur.size() != prevCount) emit model->countChanged();
        return !usedReset;
    }
};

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
    const QString folded = Models::foldForSearch(query.trimmed());
    if (m_query == query && m_foldedQuery == folded) return;
    const bool filterChanged = (m_foldedQuery != folded);
    m_query = query;
    if (filterChanged) {
#if QT_VERSION >= QT_VERSION_CHECK(6, 10, 0)
        beginFilterChange();
        m_foldedQuery = folded;
        endFilterChange(QSortFilterProxyModel::Direction::Rows);
#else
        m_foldedQuery = folded;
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
    if (m_foldedNameRole >= 0) {
        return sourceModel()->data(idx, m_foldedNameRole).toString().contains(m_foldedQuery);
    }
    const QString raw = sourceModel()->data(idx, m_nameRole).toString();
    return Models::foldForSearch(raw).contains(m_foldedQuery);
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
    : QAbstractListModel(parent),
      m_filtered(new NameFilterProxyModel(this)) {
    m_filtered->setSourceModel(this);
}

int LabelCandidateModel::rowCount(const QModelIndex& parent) const {
    return parent.isValid() ? 0 : static_cast<int>(m_rows.size());
}

QVariant LabelCandidateModel::data(const QModelIndex& index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= m_rows.size()) return {};
    const Entry& row = m_rows.at(index.row());
    switch (role) {
    case ConvIdRole: return row.id;
    case ConvNameRole: return row.name;
    case ConvAvatarRole: return row.avatar;
    case ConvIsGroupRole: return row.isGroup;
    case LabelIdRole: return row.labelId;
    case FoldedNameRole: return row.foldedName;
    default: return {};
    }
}

QHash<int, QByteArray> LabelCandidateModel::roleNames() const {
    return {{ConvIdRole, QByteArrayLiteral("convId")},
            {ConvNameRole, QByteArrayLiteral("convName")},
            {ConvAvatarRole, QByteArrayLiteral("convAvatar")},
            {ConvIsGroupRole, QByteArrayLiteral("convIsGroup")},
            {LabelIdRole, QByteArrayLiteral("labelId")},
            {FoldedNameRole, QByteArrayLiteral("foldedName")}};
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
        entry.foldedName = Models::foldForSearch(entry.name);
        next.append(std::move(entry));
    }
    ModelDiff::apply(this, m_rows, std::move(next), [](const Entry& a, const Entry& b) {
        QList<int> roles;
        if (a.name != b.name) roles << ConvNameRole << FoldedNameRole;
        if (a.avatar != b.avatar) roles << ConvAvatarRole;
        if (a.isGroup != b.isGroup) roles << ConvIsGroupRole;
        if (a.labelId != b.labelId) roles << LabelIdRole;
        return roles;
    });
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

GroupInviteModel::GroupInviteModel(QObject* parent)
    : QAbstractListModel(parent),
      m_filtered(new NameFilterProxyModel(this)) {
    m_filtered->setSourceModel(this);
}

int GroupInviteModel::rowCount(const QModelIndex& parent) const {
    return parent.isValid() ? 0 : static_cast<int>(m_rows.size());
}

QVariant GroupInviteModel::data(const QModelIndex& index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= m_rows.size()) return {};
    const Entry& row = m_rows.at(index.row());
    switch (role) {
    case GroupIdRole: return row.id;
    case GroupNameRole: return row.name;
    case GroupAvatarRole: return row.avatar;
    case GroupMemberCountRole: return row.memberCount;
    case GroupIsMemberRole: return row.isMember;
    case FoldedNameRole: return row.foldedName;
    default: return {};
    }
}

QHash<int, QByteArray> GroupInviteModel::roleNames() const {
    return {{GroupIdRole, QByteArrayLiteral("groupId")},
            {GroupNameRole, QByteArrayLiteral("groupName")},
            {GroupAvatarRole, QByteArrayLiteral("groupAvatar")},
            {GroupMemberCountRole, QByteArrayLiteral("groupMemberCount")},
            {GroupIsMemberRole, QByteArrayLiteral("groupIsMember")},
            {FoldedNameRole, QByteArrayLiteral("foldedName")}};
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
        entry.foldedName = Models::foldForSearch(entry.name);
        next.append(std::move(entry));
    }
    ModelDiff::apply(this, m_rows, std::move(next), [](const Entry& a, const Entry& b) {
        QList<int> roles;
        if (a.name != b.name) roles << GroupNameRole << FoldedNameRole;
        if (a.avatar != b.avatar) roles << GroupAvatarRole;
        if (a.memberCount != b.memberCount) roles << GroupMemberCountRole;
        if (a.isMember != b.isMember) roles << GroupIsMemberRole;
        return roles;
    });
}

void GroupInviteModel::clear() {
    setRows({});
}

LocalPeopleModel::LocalPeopleModel(QObject* parent) : QAbstractListModel(parent) {}

int LocalPeopleModel::rowCount(const QModelIndex& parent) const {
    return parent.isValid() ? 0 : static_cast<int>(m_rows.size());
}

QVariant LocalPeopleModel::data(const QModelIndex& index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= m_rows.size()) return {};
    const Entry& row = m_rows.at(index.row());
    switch (role) {
    case UidRole: return row.id;
    case NameRole: return row.name;
    case AvatarRole: return row.avatar;
    case IsFriendRole: return row.isFriend;
    case SubtitleRole: return row.subtitle;
    default: return {};
    }
}

QHash<int, QByteArray> LocalPeopleModel::roleNames() const {
    return {{UidRole, QByteArrayLiteral("uid")},
            {NameRole, QByteArrayLiteral("name")},
            {AvatarRole, QByteArrayLiteral("avatar")},
            {IsFriendRole, QByteArrayLiteral("isFriend")},
            {SubtitleRole, QByteArrayLiteral("subtitle")}};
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
        next.append(std::move(entry));
    }
    ModelDiff::apply(this, m_rows, std::move(next), [](const Entry& a, const Entry& b) {
        QList<int> roles;
        if (a.name != b.name) roles << NameRole;
        if (a.avatar != b.avatar) roles << AvatarRole;
        if (a.isFriend != b.isFriend) roles << IsFriendRole;
        if (a.subtitle != b.subtitle) roles << SubtitleRole;
        return roles;
    });
}

void LocalPeopleModel::clear() {
    setRows({});
}

ProfileGroupModel::ProfileGroupModel(QObject* parent)
    : QAbstractListModel(parent),
      m_limited(new RowLimitProxyModel(this)) {
    m_limited->setSourceModel(this);
    connect(m_limited, &RowLimitProxyModel::maxRowsChanged, this, &ProfileGroupModel::maxRowsChanged);
}

int ProfileGroupModel::rowCount(const QModelIndex& parent) const {
    return parent.isValid() ? 0 : static_cast<int>(m_rows.size());
}

QVariant ProfileGroupModel::data(const QModelIndex& index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= m_rows.size()) return {};
    const Entry& row = m_rows.at(index.row());
    switch (role) {
    case GroupIdRole: return row.id;
    case GroupNameRole: return row.name;
    case GroupAvatarRole: return row.avatar;
    case GroupMemberCountRole: return row.memberCount;
    default: return {};
    }
}

QHash<int, QByteArray> ProfileGroupModel::roleNames() const {
    return {{GroupIdRole, QByteArrayLiteral("groupId")},
            {GroupNameRole, QByteArrayLiteral("groupName")},
            {GroupAvatarRole, QByteArrayLiteral("groupAvatar")},
            {GroupMemberCountRole, QByteArrayLiteral("groupMemberCount")}};
}

void ProfileGroupModel::setRows(const QVariantList& rows) {
    if (m_rawRows == rows) return;
    m_rawRows = rows;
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
    const bool incremental = ModelDiff::apply(this, m_rows, std::move(next), [](const Entry& a, const Entry& b) {
        QList<int> roles;
        if (a.name != b.name) roles << GroupNameRole;
        if (a.avatar != b.avatar) roles << GroupAvatarRole;
        if (a.memberCount != b.memberCount) roles << GroupMemberCountRole;
        return roles;
    });
    if (incremental && m_limited->maxRows() > 0) m_limited->refilter();
    emit rowsChanged();
}

int ProfileGroupModel::maxRows() const {
    return m_limited->maxRows();
}

void ProfileGroupModel::setMaxRows(int maxRows) {
    m_limited->setMaxRows(maxRows);
}

AvatarHistoryModel::AvatarHistoryModel(QObject* parent) : QAbstractListModel(parent) {}

int AvatarHistoryModel::rowCount(const QModelIndex& parent) const {
    return parent.isValid() ? 0 : static_cast<int>(m_rows.size());
}

QVariant AvatarHistoryModel::data(const QModelIndex& index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= m_rows.size()) return {};
    const Entry& row = m_rows.at(index.row());
    switch (role) {
    case PhotoIdRole: return row.id;
    case ThumbRole: return row.thumb;
    case UrlRole: return row.url;
    default: return {};
    }
}

QHash<int, QByteArray> AvatarHistoryModel::roleNames() const {
    return {{PhotoIdRole, QByteArrayLiteral("photoId")},
            {ThumbRole, QByteArrayLiteral("thumb")},
            {UrlRole, QByteArrayLiteral("url")}};
}

void AvatarHistoryModel::setRows(const QVariantList& rows) {
    if (m_rawRows == rows) return;
    m_rawRows = rows;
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
    ModelDiff::apply(this, m_rows, std::move(next), [](const Entry& a, const Entry& b) {
        QList<int> roles;
        if (a.thumb != b.thumb) roles << ThumbRole;
        if (a.url != b.url) roles << UrlRole;
        return roles;
    });
    emit rowsChanged();
}

}

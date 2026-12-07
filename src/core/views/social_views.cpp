#include "views/social_views.h"

#include <utility>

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
void syncRows(QList<T*>& items, QObject* owner, const QVariantList& rows) {
    while (items.size() > rows.size()) items.takeLast();
    while (items.size() < rows.size()) items.append(new T(owner));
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
    return listOf(this, &m_members);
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
    return listOf(this, &m_all);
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
    m_shown = m_all;
    emit changed();
}

void MemberRoster::setShown(const QVariantList& rows) {
    syncRows(m_extra, this, rows);
    m_shown = m_extra;
    emit changed();
}

void MemberRoster::showAll() {
    m_shown = m_all;
    emit changed();
}

void MemberRoster::filterByName(const QString& query) {
    const QString needle = Models::foldForSearch(query.trimmed());
    if (needle.isEmpty()) {
        m_shown = m_all;
    } else {
        m_shown.clear();
        for (SocialMemberView* member : std::as_const(m_all)) {
            if (member->foldedName().contains(needle)) m_shown.append(member);
        }
    }
    emit changed();
}

QStringList MemberRoster::ids() const {
    QStringList out;
    out.reserve(m_all.size());
    for (const SocialMemberView* member : m_all) out.append(member->id());
    return out;
}

SocialViews::SocialViews(QObject* parent)
    : QObject(parent),
      m_groupPreview(new GroupPreviewView(this)),
      m_groupSettings(new GroupSettingsView(this)) {}

QQmlListProperty<SocialUserView> SocialViews::sentRequests() {
    return listOf(this, &m_sentRequests);
}

QQmlListProperty<GroupInviteView> SocialViews::groupInvites() {
    return listOf(this, &m_groupInvites);
}

QQmlListProperty<SocialUserView> SocialViews::friendRecommendations() {
    return listOf(this, &m_friendRecommendations);
}

QQmlListProperty<SocialMemberView> SocialViews::groupPending() {
    return listOf(this, &m_groupPending);
}

QQmlListProperty<SocialMemberView> SocialViews::groupBlocked() {
    return listOf(this, &m_groupBlocked);
}

QQmlListProperty<ForwardTargetView> SocialViews::forwardTargets() {
    return listOf(this, &m_forwardTargets);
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

}

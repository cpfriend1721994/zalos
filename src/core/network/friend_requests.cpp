#include "friend_requests.h"

#include "base/app_settings.h"
#include "base/json_view.h"
#include "profile_json.h"
#include "zalo_session.h"

#include <QJsonArray>
#include <QVariantMap>

#include <algorithm>
#include <utility>

namespace Zalos::Core::Network {

using namespace Detail;

namespace {
constexpr int kIncomingRequestType = 2;
constexpr int kGroupInvitePage = 20;
constexpr int kUnknownRecommendation = -1;
constexpr qint64 kDoubleClickMs = 400;
}

FriendRequests::FriendRequests(Hooks hooks, QObject* parent) : SessionService(hooks, parent), m_hooks(std::move(hooks)) {}

void FriendRequests::reset() {
    dropPendingReplies();
    m_incoming.clear();
    m_announced.clear();
    m_expected.clear();
    m_seen.clear();
    m_seeded = false;
    m_seenLoaded = false;
    m_sent.clear();
    m_groupInvites.clear();
    m_recommendations.clear();
    m_removedRecommendations.clear();
    m_sinceRemoval.invalidate();
    m_sentLoading = false;
    m_groupInvitesLoading = false;
    m_recommendationsLoading = false;
    setUnread(0);
    emit sentChanged();
    emit groupInvitesChanged();
    emit recommendationsChanged();
}

void FriendRequests::expect(const QString& uid) {
    m_expected.insert(uid);
}

void FriendRequests::withdraw(const QString& uid) {
    m_expected.remove(uid);
    m_announced.remove(uid);
}

void FriendRequests::refresh() {
    ZaloSession* s = session();
    if (!s) return;
    s->fetchFriendRecommendations(whileCurrent([this](bool ok, const QJsonValue& data, const QString&, int) {
        if (ok && session()) applyIncoming(data.toObject());
    }));
}

void FriendRequests::applyIncoming(const QJsonObject& data) {
    m_incoming.clear();
    QSet<QString> ids;
    for (const QJsonValue& row : data.value("recommItems").toArray()) {
        const QJsonObject info = row.toObject().value("dataInfo").toObject();
        if (info.value("recommType").toInt() != kIncomingRequestType) continue;
        Models::ContactItem item;
        item.id = idOf(info.value("userId"));
        item.name = pickName(info);
        item.avatarUrl = info.value("avatar").toString();
        item.category = "invites";
        item.subtitle = info.value("recommInfo").toObject().value("message").toString();
        m_incoming.append(item);
        if (!item.id.isEmpty()) ids.insert(item.id);
    }
    const auto gone = [&ids](const QString& id) { return !ids.contains(id); };
    if (m_seeded) m_announced.removeIf(gone);
    announceNew();
    loadSeen();
    if (m_seen.removeIf(gone) > 0) saveSeen();
    updateUnread();
    emit incomingChanged();
}

void FriendRequests::announceNew() {
    for (const Models::ContactItem& item : std::as_const(m_incoming)) {
        if (item.id.isEmpty() || m_announced.contains(item.id)) continue;
        const bool isNew = m_seeded || m_expected.contains(item.id);
        m_announced.insert(item.id);
        if (isNew) emit arrived(item.id, item.name, item.avatarUrl, item.subtitle);
    }
    m_seeded = true;
    m_expected.clear();
}

void FriendRequests::loadSeen() {
    const QString uid = m_hooks.accountUid();
    if (m_seenLoaded || uid.isEmpty()) return;
    m_seenLoaded = true;
    const QStringList ids = AppSettings::value(QStringLiteral("friendRequests/seen/") + uid).toStringList();
    m_seen = QSet<QString>(ids.cbegin(), ids.cend());
}

void FriendRequests::saveSeen() const {
    const QString uid = m_hooks.accountUid();
    if (uid.isEmpty()) return;
    QStringList ids(m_seen.cbegin(), m_seen.cend());
    ids.sort();
    AppSettings::setValue(QStringLiteral("friendRequests/seen/") + uid, ids);
}

bool FriendRequests::markAllSeen() {
    const qsizetype before = m_seen.size();
    for (const Models::ContactItem& item : std::as_const(m_incoming)) {
        if (!item.id.isEmpty()) m_seen.insert(item.id);
    }
    return m_seen.size() != before;
}

void FriendRequests::updateUnread() {
    loadSeen();
    if (m_hooks.viewingIncoming() && markAllSeen()) saveSeen();
    setUnread(int(std::count_if(m_incoming.cbegin(), m_incoming.cend(), [this](const Models::ContactItem& item) {
        return !item.id.isEmpty() && !m_seen.contains(item.id);
    })));
}

void FriendRequests::setUnread(int count) {
    if (m_unreadCount == count) return;
    m_unreadCount = count;
    emit unreadCountChanged();
}

void FriendRequests::markSeen() {
    loadSeen();
    if (markAllSeen()) saveSeen();
    setUnread(0);
}

void FriendRequests::settle(const QString& uid) {
    m_announced.remove(uid);
    if (m_seen.remove(uid)) saveSeen();
    m_incoming.removeIf([&uid](const Models::ContactItem& item) { return item.id == uid; });
    updateUnread();
}

void FriendRequests::accept(const QString& uid) {
    ZaloSession* s = session();
    if (!s || uid.isEmpty()) return;
    s->acceptFriendRequest(uid, whileCurrent([this, uid](bool ok, const QJsonValue&, const QString& error, int code) {
        if (!ok) { failNotice("Không đồng ý kết bạn được: ", "Couldn't accept the request: ", error, code); return; }
        notice(t("Đã trở thành bạn bè.", "You are now friends."));
        settle(uid);
        emit accepted(uid);
    }));
}

void FriendRequests::reject(const QString& uid) {
    ZaloSession* s = session();
    if (!s || uid.isEmpty()) return;
    s->rejectFriendRequest(uid, whileCurrent([this, uid](bool ok, const QJsonValue&, const QString& error, int code) {
        if (!ok) { failNotice("Không từ chối được lời mời: ", "Couldn't decline the request: ", error, code); return; }
        settle(uid);
        emit rejected(uid);
    }));
}

void FriendRequests::refreshSent() {
    ZaloSession* s = session();
    if (!s) return;
    m_sentLoading = true;
    emit sentChanged();
    s->fetchSentFriendRequests(whileCurrent([this](bool ok, const QJsonValue& data, const QString&, int) {
        m_sentLoading = false;
        if (ok) {
            m_sent.clear();
            const QJsonObject rows = data.toObject();
            for (const QJsonValue& value : rows) {
                const QJsonObject row = value.toObject();
                const QString uid = idOf(row.value("userId"));
                if (uid.isEmpty()) continue;
                m_sent.append(QVariantMap{{"uid", uid},
                                          {"name", pickName(row)},
                                          {"avatar", row.value("avatar").toString()},
                                          {"message", row.value("fReqInfo").toObject().value("message").toString()}});
            }
        }
        emit sentChanged();
    }));
}

void FriendRequests::cancelSent(const QString& uid) {
    ZaloSession* s = session();
    if (!s || uid.isEmpty()) return;
    s->undoFriendRequest(uid, whileCurrent([this, uid](bool ok, const QJsonValue&, const QString& error, int code) {
        if (!ok) { failNotice("Không thể thu hồi lời mời: ", "Couldn't cancel the request: ", error, code); return; }
        emit cancelled(uid);
        notice(t("Đã thu hồi lời mời kết bạn", "Friend request cancelled"));
        refreshSent();
    }));
}

void FriendRequests::refreshGroupInvites() {
    ZaloSession* s = session();
    if (!s) return;
    m_groupInvitesLoading = true;
    emit groupInvitesChanged();
    s->fetchGroupInviteBoxList(0, kGroupInvitePage, whileCurrent([this](bool ok, const QJsonValue& data, const QString&, int) {
        m_groupInvitesLoading = false;
        if (ok) {
            m_groupInvites.clear();
            for (const QJsonValue& value : data.toObject().value("invitations").toArray()) {
                const QJsonObject invite = value.toObject();
                const QJsonObject group = invite.value("groupInfo").toObject();
                const QString id = group.value("groupId").toString(invite.value("grid").toString());
                if (id.isEmpty()) continue;
                m_groupInvites.append(QVariantMap{{"groupId", id},
                                                  {"name", group.value("name").toString(id)},
                                                  {"avatar", group.value("avt").toString()},
                                                  {"memberCount", group.value("totalMember").toInt()},
                                                  {"inviterName", pickName(invite.value("inviterInfo").toObject())},
                                                  {"expiredTs", invite.value("expiredTs").toString()}});
            }
        }
        emit groupInvitesChanged();
    }));
}

void FriendRequests::dropGroupInvite(const QString& groupId) {
    m_groupInvites.removeIf([&groupId](const QVariant& row) { return row.toMap().value("groupId").toString() == groupId; });
    emit groupInvitesChanged();
}

void FriendRequests::joinGroup(const QString& groupId) {
    ZaloSession* s = session();
    if (!s || groupId.isEmpty()) return;
    s->joinGroupInviteBox(groupId, whileCurrent([this, groupId](bool ok, const QJsonValue&, const QString& error, int code) {
        if (!ok) { failNotice("Không thể tham gia nhóm: ", "Could not join group: ", error, code); return; }
        dropGroupInvite(groupId);
        emit groupJoined();
        notice(t("Đã tham gia nhóm", "Joined group"));
    }));
}

void FriendRequests::deleteGroupInvite(const QString& groupId, bool blockFuture) {
    ZaloSession* s = session();
    if (!s || groupId.isEmpty()) return;
    s->deleteGroupInviteBox({groupId}, blockFuture, whileCurrent([this, groupId](bool ok, const QJsonValue&, const QString& error, int code) {
        if (!ok) { failNotice("Không thể xóa lời mời nhóm: ", "Could not delete group invite: ", error, code); return; }
        dropGroupInvite(groupId);
        notice(t("Đã xóa lời mời nhóm", "Group invite removed"));
    }));
}

QVariantList FriendRequests::recommendations() const {
    QVariantList shown = m_recommendations;
    shown.removeIf([this](const QVariant& row) { return m_removedRecommendations.contains(row.toMap().value("id").toString()); });
    return shown;
}

void FriendRequests::refreshRecommendations() {
    ZaloSession* s = session();
    if (!s) return;
    m_recommendationsLoading = true;
    emit recommendationsChanged();
    s->fetchFriendRecommendations(whileCurrent([this](bool ok, const QJsonValue& data, const QString&, int) {
        m_recommendationsLoading = false;
        if (ok) {
            m_recommendations.clear();
            for (const QJsonValue& value : data.toObject().value("recommItems").toArray()) {
                const QJsonObject info = value.toObject().value("dataInfo").toObject();
                const QString uid = info.value("userId").toString();
                if (uid.isEmpty() || m_hooks.isKnownContact(uid)) continue;
                if (info.value("recommType").toInt() == kIncomingRequestType) continue;
                const QString name = pickName(info);
                m_recommendations.append(QVariantMap{{"id", uid},
                                                     {"name", name.isEmpty() ? uid : name},
                                                     {"avatar", info.value("avatar").toString()},
                                                     {"subtitle", info.value("recommInfo").toObject().value("message").toString()},
                                                     {"isSent", info.value("isSeenFriendReq").toBool()},
                                                     {"source", info.value("recommSrc").toInt(kUnknownRecommendation)},
                                                     {"type", info.value("recommType").toInt(kUnknownRecommendation)}});
            }
        }
        emit recommendationsChanged();
    }));
}

void FriendRequests::removeRecommendation(const QString& uid) {
    ZaloSession* s = session();
    if (!s || uid.isEmpty() || m_removedRecommendations.contains(uid)) return;
    if (m_sinceRemoval.isValid() && !m_sinceRemoval.hasExpired(kDoubleClickMs)) return;
    const auto found = std::find_if(m_recommendations.cbegin(), m_recommendations.cend(),
                                    [&uid](const QVariant& row) { return row.toMap().value("id").toString() == uid; });
    if (found == m_recommendations.cend()) return;
    const QVariantMap person = found->toMap();
    m_sinceRemoval.start();
    m_removedRecommendations.insert(uid);
    emit recommendationsChanged();
    s->removeFriendRecommendation(uid, person.value("source").toInt(), person.value("type").toInt(),
                                  whileCurrent([this, uid](bool ok, const QJsonValue&, const QString& error, int code) {
        if (ok) return;
        m_removedRecommendations.remove(uid);
        emit recommendationsChanged();
        failNotice("Không xóa được gợi ý kết bạn: ", "Couldn't remove the suggestion: ", error, code);
    }));
}

}

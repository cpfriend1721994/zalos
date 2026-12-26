#include "zalo_session.h"
#include "base/json_view.h"

#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

namespace Zalos::Core::Network {

void ZaloSession::fetchGroupIds(Callback cb) {
    apiGet("group_poll", "/api/group/getlg/v4", {}, cb);
}

void ZaloSession::fetchGroupInfo(const QStringList& groupIds, Callback cb) {
    QJsonObject verMap;
    for (const QString& id : groupIds) verMap.insert(id, 0);
    apiPost("group", "/api/group/getmg-v2", {{"gridVerMap", compactJson(verMap)}}, cb);
}

void ZaloSession::createGroup(const QString& name, const QStringList& members, Callback cb) {
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    QJsonArray memberArr;
    QJsonArray memberTypes;
    for (const QString& m : members) {
        memberArr.append(m);
        memberTypes.append(-1);
    }
    QJsonObject params{
        {"clientId", now},
        {"gname", name.isEmpty() ? QString::number(now) : name},
        {"gdesc", QJsonValue::Null},
        {"members", memberArr},
        {"membersTypes", memberTypes},
        {"nameChanged", name.isEmpty() ? 0 : 1},
        {"createLink", 1},
        {"clientLang", m_language},
        {"imei", m_imei},
        {"zsource", 601},
    };
    apiPost("group", "/api/group/create/v2", params, cb, {{"__params_in_query", "1"}});
}

void ZaloSession::setGroupDeputy(const QString& groupId, const QString& memberId, bool add, Callback cb) {
    QJsonObject params{{"grid", groupId}, {"imei", m_imei}};
    params.insert("members", QJsonArray{memberId});
    apiGet("group", add ? "/api/group/admins/add" : "/api/group/admins/remove", params, cb);
}

void ZaloSession::changeGroupOwner(const QString& groupId, const QString& memberId, Callback cb) {
    apiGet("group", "/api/group/change-owner",
           {{"grid", groupId}, {"newAdminId", memberId}, {"imei", m_imei}, {"language", m_language}}, cb);
}

void ZaloSession::disperseGroup(const QString& groupId, Callback cb) {
    apiPost("group", "/api/group/disperse", {{"grid", groupId}, {"imei", m_imei}}, cb);
}

void ZaloSession::fetchGroupLink(const QString& groupId, Callback cb) {
    apiGet("group", "/api/group/link/detail", {{"grid", groupId}, {"imei", m_imei}}, cb);
}

void ZaloSession::newGroupLink(const QString& groupId, Callback cb) {
    apiGet("group", "/api/group/link/new", {{"grid", groupId}, {"imei", m_imei}}, cb);
}

void ZaloSession::disableGroupLink(const QString& groupId, Callback cb) {
    apiGet("group", "/api/group/link/disable", {{"grid", groupId}}, cb);
}

void ZaloSession::fetchGroupLinkInfo(const QString& link, int memberPage, Callback cb) {
    apiGet("group", "/api/group/link/ginfo",
           {{"link", link}, {"avatar_size", 120}, {"member_avatar_size", 120}, {"mpage", qMax(1, memberPage)}}, cb);
}

void ZaloSession::joinGroupLink(const QString& link, Callback cb) {
    apiGet("group", "/api/group/link/join", {{"link", link}, {"clientLang", m_language}}, cb);
}

void ZaloSession::fetchPendingMembers(const QString& groupId, Callback cb) {
    apiGet("group", "/api/group/pending-mems/list", {{"grid", groupId}, {"imei", m_imei}}, cb);
}

void ZaloSession::reviewPendingMembers(const QString& groupId, const QStringList& memberIds, bool approve,
                                       Callback cb) {
    apiGet("group", "/api/group/pending-mems/review",
           {{"grid", groupId}, {"members", QJsonArray::fromStringList(memberIds)}, {"isApprove", approve ? 1 : 0}},
           cb);
}

void ZaloSession::updateGroupSettings(const QString& groupId, const QJsonObject& setting, Callback cb) {
    static const char* const kKeys[] = {"blockName", "signAdminMsg", "setTopicOnly", "enableMsgHistory",
                                        "joinAppr", "lockCreatePost", "lockCreatePoll", "lockSendMsg",
                                        "lockViewMember", "bannFeature", "dirtyMedia", "banDuration"};
    QJsonObject params;
    for (const char* key : kKeys) params.insert(key, setting.value(key).toInt());
    params.insert("blocked_members", QJsonArray{});
    params.insert("grid", groupId);
    params.insert("imei", m_imei);
    apiGet("group", "/api/group/setting/update", params, cb);
}

void ZaloSession::fetchBlockedMembers(const QString& groupId, int page, int count, Callback cb) {
    apiGet("group", "/api/group/blockedmems/list",
           {{"grid", groupId}, {"page", qMax(1, page)}, {"count", qBound(1, count, 200)}, {"imei", m_imei}}, cb);
}

void ZaloSession::setMembersBlocked(const QString& groupId, const QStringList& memberIds, bool blocked, Callback cb) {
    apiGet("group", blocked ? "/api/group/blockedmems/add" : "/api/group/blockedmems/remove",
           {{"grid", groupId}, {"members", QJsonArray::fromStringList(memberIds)}}, cb);
}

void ZaloSession::inviteToGroups(const QString& userId, const QStringList& groupIds, Callback cb) {
    apiGet("group", "/api/group/invite/multi",
           {{"grids", QJsonArray::fromStringList(groupIds)}, {"member", userId}, {"memberType", -1},
            {"srcInteraction", 2}, {"clientLang", m_language}}, cb);
}

void ZaloSession::changeGroupName(const QString& groupId, const QString& newName, Callback cb) {
    const QJsonObject params{
        {"grid", groupId},
        {"gname", newName.isEmpty() ? QString::number(QDateTime::currentMSecsSinceEpoch()) : newName},
        {"imei", m_imei}
    };
    apiPost("group", "/api/group/updateinfo", params, cb);
}

void ZaloSession::updateGroupInfo(const QString& groupId, const QString& name, const QString& desc, Callback cb) {
    const QJsonObject params{
        {"grid", groupId},
        {"gname", name.isEmpty() ? QString::number(QDateTime::currentMSecsSinceEpoch()) : name},
        {"gdesc", desc},
        {"imei", m_imei}
    };
    apiPost("group", "/api/group/updateinfo", params, cb);
}

void ZaloSession::addUserToGroup(const QString& groupId, const QStringList& memberIds, Callback cb) {
    QJsonArray memberArr;
    QJsonArray memberTypes;
    for (const QString& m : memberIds) {
        memberArr.append(m);
        memberTypes.append(-1);
    }
    const QJsonObject params{
        {"grid", groupId},
        {"members", memberArr},
        {"memberTypes", memberTypes},
        {"imei", m_imei},
        {"clientLang", m_language}
    };
    apiPost("group", "/api/group/invite/v2", params, cb);
}

void ZaloSession::removeUserFromGroup(const QString& groupId, const QString& memberId, Callback cb) {
    const QJsonObject params{
        {"grid", groupId},
        {"members", QJsonArray{memberId}},
        {"imei", m_imei}
    };
    apiPost("group", "/api/group/kickout", params, cb);
}

void ZaloSession::leaveGroup(const QString& groupId, bool silent, Callback cb) {
    const QJsonObject params{
        {"grids", QJsonArray{groupId}},
        {"imei", m_imei},
        {"silent", silent ? 1 : 0},
        {"language", m_language}
    };
    apiPost("group", "/api/group/leave", params, cb);
}

void ZaloSession::fetchGroupMembersInfo(const QStringList& memberIds, Callback cb) {
    QJsonArray ids;
    for (const QString& id : memberIds) ids.append(id.endsWith("_0") ? id : id + "_0");
    apiGet("profile", "/api/social/group/members", {{"friend_pversion_map", ids}}, cb);
}

void ZaloSession::fetchGroupInviteBoxList(int page, int invPerPage, Callback cb) {
    QJsonObject params{
        {"mpage", 1},
        {"page", page},
        {"invPerPage", invPerPage},
        {"mcount", 10},
        {"lastGroupId", QJsonValue()},
        {"avatar_size", 120},
        {"member_avatar_size", 120},
    };
    apiGet("group", "/api/group/inv-box/list", params, cb);
}

void ZaloSession::joinGroupInviteBox(const QString& groupId, Callback cb) {
    apiGet("group", "/api/group/inv-box/join", QJsonObject{
        {"grid", groupId},
        {"lang", "vi"},
    }, cb);
}

void ZaloSession::deleteGroupInviteBox(const QStringList& groupIds, bool blockFuture, Callback cb) {
    QJsonArray inv;
    for (const QString& gid : groupIds) {
        inv.append(QJsonObject{{"grid", gid}});
    }
    apiGet("group", "/api/group/inv-box/mdel-inv", QJsonObject{
        {"invitations", QString::fromUtf8(QJsonDocument(inv).toJson(QJsonDocument::Compact))},
        {"block", blockFuture ? 1 : 0},
    }, cb);
}

void ZaloSession::upgradeGroupToCommunity(const QString& groupId, Callback cb) {
    apiGet("group", "/api/group/upgrade/community", QJsonObject{
        {"grId", groupId},
        {"language", m_language},
    }, cb);
}

}

// SPDX-License-Identifier: BSD-3-Clause
#include "engine_core.h"
#include "engine_internal.h"

#include "group_invites.h"
#include "js.h"
#include "json_cpp.h"

#include <QHash>
#include <QTimer>

#include <algorithm>
#include <utility>

namespace zcall {

using namespace internal;

namespace {

constexpr int kNoticeMs = 5000;

bool canInvite(const Call& c) {
    return c.group && c.role == QLatin1String("caller") && c.state == QLatin1String("connected") && c.localUid != 0
           && c.localUid == c.hostCall;
}

QString refusalCode(const QString& act, const QJsonObject& d) {
    static const QHash<QString, QString> acts{
        {QStringLiteral("group_reject"), QStringLiteral("memberDeclined")},
        {QStringLiteral("group_declined"), QStringLiteral("memberDeclined")},
        {QStringLiteral("group_refuse"), QStringLiteral("memberDeclined")},
        {QStringLiteral("group_busy"), QStringLiteral("memberBusy")},
        {QStringLiteral("group_not_pickup"), QStringLiteral("memberNoAnswer")},
        {QStringLiteral("group_no_answer"), QStringLiteral("memberNoAnswer")},
    };
    if (act == QLatin1String("group_broadcast")) return memberStateCode(d.value("callState"));
    if (act == QLatin1String("group_answer")) {
        const QJsonObject inner = js::parseMaybeJson(js::truthy(d.value("params")) ? d.value("params") : d.value("data"));
        const QJsonValue status = js::truthy(d.value("status")) ? d.value("status") : inner.value("status");
        return num(status) == 3 ? QStringLiteral("memberDeclined") : QString();
    }
    return acts.value(act);
}

}

void EngineCore::uiInvite(const QJsonArray& people) {
    const CallPtr c = m_call;
    if (!c || !canInvite(*c)) return;
    const QStringList busy = busyInviteIds(*c);
    std::vector<Call::InvitePartner> fresh;
    QStringList ids;
    for (const QJsonValue& v : people) {
        const QJsonObject p = v.toObject();
        const QString id = strOr(p.value("id"));
        if (id.isEmpty() || busy.contains(id) || ids.contains(id)) continue;
        ids << id;
        fresh.push_back({strOr(p.value("name")), strOr(p.value("avatar")), id});
    }
    if (ids.isEmpty()) return;
    if (activeMembers(*c) + 1 + int(ids.size()) > c->maxUsers) {
        groupMemberNotice(QStringLiteral("groupFull"));
        return;
    }
    for (const Call::InvitePartner& p : fresh) {
        const double uid = inviteUid(*c, p.id);
        const MemberKey key = uid != 0 ? MemberKey::ofUid(uid) : MemberKey::ofStr(p.id);
        addInvitee(*c, p);
        Member m;
        m.name = p.name;
        m.avatar = p.avatar;
        m.state = QStringLiteral("calling");
        m.camOff = true;
        m.ringSince = now();
        c->setMember(key, m);
        c->greeted.remove(uid);
    }
    if (c->ringTimer) c->ringTimer->start();
    c->invitesInFlight.insert(ids.first(), ids);
    log(QStringLiteral("group call: inviting %1 more member(s)").arg(ids.size()));
    const QJsonArray idArr = QJsonArray::fromStringList(ids);
    send(QStringLiteral("sendSignal"), 12435,
         {{"callId", c->callId},
          {"callType", c->callType},
          {"calleeId", ids.first()},
          {"data", jsonCpp(QJsonObject{{"groupId", !c->groupIdStr.isEmpty() ? c->groupIdStr : fmtNum(c->groupId)},
                                       {"groupName", c->title},
                                       {"hostCall", c->hostCall},
                                       {"maxUsers", c->maxUsers},
                                       {"noiseId", idArr}})},
          {"hostCall", c->hostCall},
          {"partners", jsonCpp(idArr)},
          {"session", c->sessId}});
    groupStatus();
}

void EngineCore::groupInviteAnswered(const QJsonObject& data) {
    const CallPtr c = m_call;
    if (!c || !c->group) return;
    const QStringList asked = c->invitesInFlight.take(strOr(data.value("calleeId")));
    if (asked.isEmpty()) return;
    QJsonObject body = js::parseMaybeJson(data.value("data"));
    const QJsonObject params = js::parseMaybeJson(data.value("params"));
    for (auto it = params.begin(); it != params.end(); ++it) body.insert(it.key(), it.value());
    if (body.isEmpty()) body = data;
    const QHash<double, QString> matched = addedInvites(body.value("toId"), body.value("noise"), asked);
    const bool refused = matched.isEmpty() && (data.value("failed").toBool() || jsOr0(num(data.value("status"))) != 0);
    log(QStringLiteral("group invite answered: %1 asked, %2 matched%3")
            .arg(asked.size())
            .arg(matched.size())
            .arg(refused ? QStringLiteral(", refused") : QString()));
    bindInvitees(*c, matched);
    const QStringList failed = refused ? asked : failedInvites(body, asked);
    QStringList names;
    bool dropped = false;
    for (const QString& id : failed) {
        const double uid = inviteUid(*c, id);
        Member* m = c->member(uid != 0 ? MemberKey::ofUid(uid) : MemberKey::ofStr(id));
        if (!m || m->state != QLatin1String("calling")) continue;
        m->state = QStringLiteral("left");
        m->ringSince = 0;
        dropped = true;
        if (!m->name.isEmpty()) names << m->name;
    }
    if (dropped) groupMemberNotice(QStringLiteral("groupInviteFailed"), names.join(QStringLiteral(", ")));
    groupStatus();
    if (dropped) groupCheckEmpty(QStringLiteral("inviteFailed"));
}

void EngineCore::groupUsersAdded(const QJsonObject& d) {
    const CallPtr c = m_call;
    if (!c || !c->group) return;
    bindInvitees(*c, announcedInvites(d));
    const QVector<double> added = uidsOf(d.value("toId"));
    const QJsonArray people = d.value("partnerInfo").toArray();
    log(QStringLiteral("group call: %1 people in the add notice").arg(people.size()));
    for (const QJsonValue& v : people) {
        const QJsonObject p = v.toObject();
        const double uid = jsOr0(num(p.value("userId")));
        if (uid == 0 || uid == c->localUid || (c->shareScreenId != 0 && uid == c->shareScreenId)) continue;
        const double state = num(p.value("callState"));
        const MemberKey key = MemberKey::ofUid(uid);
        const Member* known = c->member(key);
        const bool active = known && memberActive(*known);
        if (state == 3 && !(known && known->state == QLatin1String("incall")))
            groupMember(uid, MemberInfo{QStringLiteral("incall"), num(p.value("audioState")) == 1, num(p.value("videoState")) == 1});
        else if ((state == 0 || state == 1) && !active && (!known || added.contains(uid)))
            groupMember(uid, MemberInfo{QStringLiteral("calling"), std::nullopt, true});
        Member* m = c->member(key);
        if (!m || !m->name.isEmpty()) continue;
        m->name = strOr(p.value("name"));
        m->avatar = strOr(p.value("avatar"));
    }
    groupStatus();
}

bool EngineCore::groupRefused(double uid, const QString& act, const QJsonObject& d) {
    const QString code = refusalCode(act, d);
    if (code.isEmpty()) return false;
    groupMemberGone(MemberKey::ofUid(uid), code);
    return true;
}

void EngineCore::groupMemberGone(const MemberKey& key, const QString& code) {
    const CallPtr c = m_call;
    if (!c || !c->group) return;
    if (key.numeric && !c->member(key) && c->inviteIdByUid.contains(key.uid)) applyRinging(*c, {key.uid});
    Member* m = c->member(key);
    if (!m || !memberActive(*m)) return;
    const bool inCall = m->state == QLatin1String("incall");
    if (inCall && code != QLatin1String("memberNotJoined")) return;
    const bool known = inCall || m->joined;
    const QString name = m->name;
    log(QStringLiteral("group member gone: %1 %2").arg(key.numeric ? fmtNum(key.uid) : QStringLiteral("unmatched"), known ? QStringLiteral("left") : code));
    m->state = QStringLiteral("left");
    m->ringSince = 0;
    if (!known) groupMemberNotice(code, name);
    groupStatus();
    groupCheckEmpty(code);
}

void EngineCore::groupMemberNotice(const QString& code, const QString& name) {
    const CallPtr c = m_call;
    if (!c || c->state != QLatin1String("connected")) return;
    m_ui->notice(code, QJsonObject{{"inviter", name}});
    const int turn = ++c->noticeTurn;
    std::weak_ptr<Call> weak = c;
    later(kNoticeMs, [this, weak, turn] {
        const CallPtr c = weak.lock();
        if (!c || m_call != c || c->noticeTurn != turn) return;
        if (c->audioNotice.isEmpty()) m_ui->clearNotice();
        else m_ui->notice(c->audioNotice);
    });
}

void EngineCore::groupInviteToUi() {
    const CallPtr c = m_call;
    if (!c || !m_ui->rich() || !canInvite(*c)) return;
    const QJsonObject info{{"busy", QJsonArray::fromStringList(busyInviteIds(*c))},
                           {"room", std::max(0, int(c->maxUsers) - 1 - activeMembers(*c))}};
    const QString key = QString::fromUtf8(jsonStringify(info));
    if (key == c->inviteKey) return;
    c->inviteKey = key;
    m_ui->extra(QStringLiteral("invite"), info);
}

}

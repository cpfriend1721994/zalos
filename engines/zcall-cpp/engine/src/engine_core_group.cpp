// SPDX-License-Identifier: BSD-3-Clause
#include "engine_core.h"
#include "engine_internal.h"

#include "group_invites.h"
#include "js.h"
#include "json_cpp.h"

#include <QJsonDocument>
#include <QTimer>

#include <algorithm>
#include <cmath>
#include <utility>

namespace zcall {

using namespace internal;

void EngineCore::onGroupControl(const QString& act, const QJsonObject& d) {
    const CallPtr c = m_call;
    if (act == QLatin1String("group_request")) return groupIncoming(d);
    if (!c || !c->group) return;
    const QJsonValue id = d.contains("id") ? d.value("id") : d.value("callId");
    if (!id.isUndefined() && num(id) != c->callId) return;
    const double who = jsOr0(num(js::truthy(d.value("userId")) ? d.value("userId") : d.value("fromId")));
    if (act == QLatin1String("group_add_user")) return groupUsersAdded(d);
    if (who != 0 && who != c->localUid && groupRefused(who, act, d)) return;
    if (act == QLatin1String("group_broadcast")) {
        if (who != 0 && who != c->localUid)
            groupMember(who, MemberInfo{num(d.value("callState")) == 3 ? QStringLiteral("incall") : QStringLiteral("ringing"),
                                        num(d.value("audioState")) == 1, num(d.value("videoState")) == 1});
        return;
    }
    if (act == QLatin1String("group_answer")) {
        if (c->state == QLatin1String("incoming") && (who == 0 || who == c->localUid)) {
            log(QStringLiteral("group call over before we answered: answered on another device"));
            groupFinish(0, QStringLiteral("groupEnded"), false, false);
            return;
        }
        if (who != 0 && who != c->localUid) {
            groupMember(who, MemberInfo{QStringLiteral("incall"), std::nullopt, std::nullopt});
            groupGreet(who);
        }
        return;
    }
    if (act == QLatin1String("group_ring_ring")) {
        if (who != 0 && who != c->localUid) {
            const Member* m = c->member(MemberKey::ofUid(who));
            if (!m || m->state != QLatin1String("incall")) groupMember(who, MemberInfo{QStringLiteral("ringing"), std::nullopt, std::nullopt});
        }
        return;
    }
    if (act == QLatin1String("group_end_call") || act == QLatin1String("group_cancel")) {
        if (c->state == QLatin1String("incoming") && (who == 0 || who == c->hostCall || who == c->localUid)) {
            log(QStringLiteral("group call over before we answered: %1 %2")
                    .arg(act, who == c->localUid ? QStringLiteral("handled on another device") : QStringLiteral("cancelled")));
            groupFinish(0, QStringLiteral("groupEnded"), false, false);
            return;
        }
        if (who == c->localUid) {
            log(QStringLiteral("group call: Zalo reports our own end_call"));
            groupFinish(c->state == QLatin1String("connected") ? 50 : 0, QStringLiteral("groupEnded"), false, true);
            return;
        }
        if (who == 0) return;
        const Member* m = c->member(MemberKey::ofUid(who));
        if (m ? memberWaiting(*m) : c->inviteIdByUid.contains(who)) groupMemberGone(MemberKey::ofUid(who), QStringLiteral("memberNotJoined"));
        else groupMemberLeft(who, act);
        return;
    }
    log(QStringLiteral("group control %1").arg(act));
}

void EngineCore::groupOutgoing(const QJsonObject& data) {
    const QJsonObject g = data.value("groupInfo").toObject();
    const QJsonValue pv = data.value("partner");
    QJsonArray partners;
    if (pv.isArray()) partners = pv.toArray();
    else if (js::truthy(pv)) partners.append(pv);
    auto c = std::make_shared<Call>();
    QStringList ids;
    std::vector<Call::InvitePartner> invite;
    for (int i = 0; i < partners.size(); ++i) {
        const QJsonObject p = partners[i].toObject();
        const QString id = strOr(p.value("id"));
        if (!id.isEmpty()) ids << id;
        const QString key = js::truthy(p.value("id")) ? str(p.value("id")) : QString::number(i + 1);
        Member m;
        m.name = strOr(p.value("name"));
        m.avatar = strOr(p.value("avatar"));
        m.state = QStringLiteral("calling");
        m.camOff = true;
        c->setMember(MemberKey::ofStr(key), m);
        invite.push_back({m.name, m.avatar, id});
    }
    c->group = true;
    c->role = QStringLiteral("caller");
    c->state = QStringLiteral("calling");
    c->callId = newCallId();
    c->groupIdStr = strOr(g.value("id"));
    c->callType = isNum(data.value("type"), 6) ? 1 : 0;
    c->sessId = QString();
    c->title = strOr(g.value("name"), strOr(g.value("groupName"), QStringLiteral("Cuộc gọi nhóm")));
    c->avatar = strOr(g.value("avatar"));
    const double mu = jsOr0(num(g.value("maxUsers")));
    c->maxUsers = mu != 0 ? mu : 8;
    c->invited = ids;
    c->invitePartners = invite;
    c->pingMs = 9000;
    m_call = c;
    log(QStringLiteral("outgoing group call %1: %2 member(s)").arg(fmtNum(c->callId)).arg(ids.size()));
    send(QStringLiteral("update"), QStringLiteral("callState"), {{"state", "incall"}});
    send(QStringLiteral("response"), QStringLiteral("show"), {{"error", 0}, {"extendData", "success"}});
    const QJsonArray idArr = QJsonArray::fromStringList(ids);
    send(QStringLiteral("sendSignal"), 12433,
         {{"callId", c->callId},
          {"data", jsonCpp(QJsonObject{{"extraData", ""},
                                       {"groupAvatar", c->avatar},
                                       {"groupId", c->groupIdStr},
                                       {"groupName", c->title},
                                       {"maxUsers", c->maxUsers},
                                       {"noiseId", jsonCpp(idArr)}})},
          {"groupId", c->groupIdStr},
          {"partners", jsonCpp(idArr)},
          {"typeRequest", 1}});
    QJsonArray initial;
    for (const auto& [k, m] : c->members)
        initial.append(QJsonObject{{"src", k.toJson()}, {"name", m.name}, {"avatar", m.avatar}, {"muted", m.muted}, {"camOff", m.camOff}, {"state", m.state}});
    UiOpen o;
    o.title = c->title;
    o.statusCode = QStringLiteral("groupCalling");
    o.avatar = c->avatar;
    o.video = true;
    o.group = true;
    o.selfAvatar = selfAvatar();
    o.members = initial;
    m_ui->open(o);
    groupMembersToUi();
    std::weak_ptr<Call> weak = c;
    c->ringTimer = timer(envMs("ZCALL_GROUP_RING_MS", 60000), false, [this, weak] {
        const CallPtr c = weak.lock();
        if (c && m_call == c && !c->answered && c->state != QLatin1String("ended")) {
            log(QStringLiteral("group call: nobody answered"));
            groupHangup(QStringLiteral("no-answer"));
        }
    });
}

void EngineCore::groupRequestAnswered(const QJsonObject& data) {
    const CallPtr c = m_call;
    QJsonObject p = js::parseMaybeJson(data.value("data"));
    const QJsonObject params = js::parseMaybeJson(data.value("params"));
    for (auto it = params.begin(); it != params.end(); ++it) p.insert(it.key(), it.value());
    const QJsonObject setting = js::parseMaybeJson(p.value("callSetting"));
    QJsonObject summary{{"keys", QJsonArray::fromStringList(p.keys())}, {"settingKeys", QJsonArray::fromStringList(setting.keys())}};
    summary.insert("status", p.value("status"));
    summary.insert("msg", p.value("msg"));
    log(QStringLiteral("group call request answered: %1").arg(QString::fromUtf8(jsonStringify(summary))));
    const double status = jsOr0(num(p.contains("status") ? p.value("status") : data.value("status")));
    c->hostCall = jsOr0(num(js::truthy(data.value("hostCall")) ? data.value("hostCall") : p.value("hostCall")));
    c->localUid = c->hostCall;
    if (js::truthy(p.value("callId"))) c->callId = num(p.value("callId"));
    if (js::truthy(p.value("groupId")) && num(p.value("groupId")) < 0x7fffffff) c->groupId = num(p.value("groupId"));
    if (js::truthy(p.value("interval"))) {
        const double iv = num(p.value("interval"));
        c->pingMs = iv < 1000 ? iv * 1000 : iv;
    }
    c->inviteIdByUid = inviteIdsByUid(p.value("toId"), p.value("noise"), c->invited);
    if (!c->inviteIdByUid.isEmpty()) log(QStringLiteral("group call: %1 invitees matched to members").arg(c->inviteIdByUid.size()));
    c->sessId = strOr(setting.value("session"), strOr(p.value("session")));
    c->servers = setting.value("servers").isArray() ? setting.value("servers").toArray() : QJsonArray();
    c->config = js::parseMaybeJson(setting.value("zrtcConfig"));
    if (status != 0 || str(c->sessId).isEmpty() || c->servers.isEmpty() || c->localUid == 0) {
        log(QStringLiteral("group call request refused / incomplete"));
        c->state = QStringLiteral("failed");
        const QString msg = strOr(p.value("msg"));
        if (!msg.isEmpty()) m_ui->status(QStringLiteral("groupCallFailedReason"), 0, QJsonObject{{"message", msg}});
        else m_ui->status(QStringLiteral("groupCallFailed"));
        std::weak_ptr<Call> weak = c;
        later(3000, [this, weak] {
            const CallPtr cur = weak.lock();
            if (cur && m_call == cur && cur->state != QLatin1String("ended")) {
                groupFinish(0, QStringLiteral("groupCallFailed"), false, false);
            }
        });
        return;
    }
    c->state = QStringLiteral("connecting");
    NegotiatedParams np;
    np.muted = c->muted;
    np.speakerOff = c->speakerOff;
    np.group = true;
    np.host = true;
    np.servers = c->servers;
    np.config = c->config;
    np.sessId = str(c->sessId);
    np.callId = c->callId;
    np.role = QStringLiteral("caller");
    np.localUid = c->localUid;
    np.hostCall = c->hostCall;
    m_media->onNegotiated(np);
    m_ui->setPlainMedia(plainGroupMedia(np));
    groupCameraProfile();
    std::weak_ptr<Call> weak = c;
    m_media->prepare(QStringLiteral("caller"), [this, weak](std::optional<InitReply> best) {
        const CallPtr c = weak.lock();
        if (!c || m_call != c || c->state != QLatin1String("connecting")) return;
        if (!best && m_media->sendUdp()) {
            c->state = QStringLiteral("failed");
            m_ui->status(QStringLiteral("groupJoinRejected"));
            std::weak_ptr<Call> weak = c;
            later(3000, [this, weak] {
                const CallPtr cur = weak.lock();
                if (cur && m_call == cur && cur->state != QLatin1String("ended")) {
                    groupFinish(0, QStringLiteral("groupJoinRejected"), false, false);
                }
            });
            return;
        }
        m_media->start(QStringLiteral("caller"), QString());
        c->state = QStringLiteral("connected");
        c->startedAt = wallNow();
        c->startedMono = now();
        QJsonObject srv = best && !best->server.raw.isEmpty() ? best->server.raw : c->servers.at(0).toObject();
        auto pick = [&srv](const char* a, const char* b) {
            const QJsonValue v = srv.value(QLatin1String(a));
            if (js::truthy(v)) return v;
            if (b) {
                const QJsonValue w = srv.value(QLatin1String(b));
                if (js::truthy(w)) return w;
            }
            return QJsonValue(QString());
        };
        const QJsonObject inner{{"groupAvatar", c->avatar},
                                {"groupName", c->title},
                                {"hostCall", c->hostCall},
                                {"maxUsers", c->maxUsers},
                                {"noiseId", QJsonArray::fromStringList(c->invited)}};
        const QJsonObject outer{{"codec", ""},
                                {"data", jsonCpp(inner)},
                                {"extendData", ""},
                                {"rtcpAddress", pick("rtcpaddr", nullptr)},
                                {"rtcpAddressIPv6", pick("rtcpaddrIPv6", "rtcpIPv6")},
                                {"rtpAddress", pick("rtpaddr", nullptr)},
                                {"rtpAddressIPv6", pick("rtpaddrIPv6", "rtpIPv6")}};
        send(QStringLiteral("sendSignal"), 12434,
             {{"callId", c->callId},
              {"callType", c->callType},
              {"data", jsonCpp(outer)},
              {"groupId", c->groupIdStr},
              {"partners", jsonCpp(QJsonArray::fromStringList(c->invited))},
              {"session", c->sessId}});
        groupBroadcast();
        c->pingTimer = timer(int(c->pingMs), true, [this] { groupPing(); });
        groupStatus();
    });
}

void EngineCore::groupIncoming(const QJsonObject& d) {
    if (m_call) {
        log(QStringLiteral("group call while in a call; ignored %1").arg(str(d.value("id"))));
        return;
    }
    m_groupNotice.reset();
    const QJsonObject setting = js::parseMaybeJson(d.value("callSetting"));
    const double localUid = jsOr0(num(d.value("receiverId")));
    auto c = std::make_shared<Call>();
    if (d.value("partnerInfo").isArray()) {
        for (const QJsonValue& pv : d.value("partnerInfo").toArray()) {
            const QJsonObject p = pv.toObject();
            const double uid = jsOr0(num(p.value("userId")));
            if (uid == 0 || uid == localUid) continue;
            Member m;
            m.name = strOr(p.value("name"));
            m.avatar = strOr(p.value("avatar"));
            m.state = num(p.value("callState")) == 3 ? QStringLiteral("incall") : QStringLiteral("ringing");
            m.muted = num(p.value("audioState")) == 1;
            m.camOff = num(p.value("videoState")) == 1;
            c->setMember(MemberKey::ofUid(uid), m);
        }
    }
    const double interval = jsOr0(num(d.value("interval")));
    c->group = true;
    c->role = QStringLiteral("callee");
    c->state = QStringLiteral("incoming");
    c->callId = num(d.value("id"));
    c->hostCall = jsOr0(num(d.value("hostCall")));
    c->groupId = jsOr0(num(d.value("groupId")));
    c->localUid = localUid;
    c->callType = num(d.value("callType")) == 1 ? 1 : 0;
    c->sessId = strOr(setting.value("session"), strOr(d.value("session")));
    c->servers = setting.value("servers").isArray() ? setting.value("servers").toArray() : QJsonArray();
    c->config = js::parseMaybeJson(setting.value("zrtcConfig"));
    c->title = strOr(d.value("groupName"), QStringLiteral("Cuộc gọi nhóm"));
    c->avatar = strOr(d.value("groupAvatar"));
    c->pingMs = interval != 0 ? (interval < 1000 ? interval * 1000 : interval) : 10000;
    m_call = c;
    log(QStringLiteral("incoming group call %1: %2 server(s), %3 member(s), session %4 chars")
            .arg(fmtNum(c->callId))
            .arg(c->servers.size())
            .arg(c->members.size())
            .arg(str(c->sessId).size()));
    if (str(c->sessId).isEmpty() || c->servers.isEmpty() || c->localUid == 0) {
        log(QStringLiteral("group_request without session / servers / receiverId; not answering"));
        m_call.reset();
        incomingGroupNotice(d);
        return;
    }
    send(QStringLiteral("update"), QStringLiteral("callState"), {{"state", "incall"}});
    send(QStringLiteral("sendSignal"), 12439,
         {{"callId", c->callId},
          {"data", jsonCpp(QJsonObject{{"callType", 1}, {"extraData", ""}, {"status", 1}})},
          {"hostCall", c->hostCall},
          {"session", c->sessId},
          {"status", 1}});
    const Member* hm = c->member(MemberKey::ofUid(c->hostCall));
    const QString host = hm && !hm->name.isEmpty() ? hm->name : strOr(d.value("Dname"));
    UiIncoming o;
    o.title = c->title;
    o.statusCode = QStringLiteral("incomingGroupInvite");
    o.statusParams = QJsonObject{{"inviter", host}};
    o.inviter = host;
    o.avatar = c->avatar;
    o.video = true;
    o.group = true;
    o.selfAvatar = selfAvatar();
    m_ui->incoming(o, [this](bool camStartOff) { groupAnswer(camStartOff); }, [this](const QString& why) { groupReject(why); });
}

void EngineCore::groupAnswer(bool camStartOff) {
    const CallPtr c = m_call;
    if (!c || !c->group || c->state != QLatin1String("incoming")) return;
    c->cameraOn = !camStartOff;
    m_media->setGroupCamera(!camStartOff);
    c->state = QStringLiteral("connecting");
    NegotiatedParams np;
    np.muted = c->muted;
    np.speakerOff = c->speakerOff;
    np.group = true;
    np.host = false;
    np.servers = c->servers;
    np.config = c->config;
    np.srtpMode = c->config.value("srtpMode");
    np.sessId = str(c->sessId);
    np.callId = c->callId;
    np.role = QStringLiteral("callee");
    np.localUid = c->localUid;
    np.hostCall = c->hostCall;
    m_media->onNegotiated(np);
    m_ui->setPlainMedia(plainGroupMedia(np));
    m_ui->status(QStringLiteral("connecting"));
    groupCameraProfile();
    std::weak_ptr<Call> weak = c;
    m_media->prepare(QStringLiteral("callee"), [this, weak](std::optional<InitReply> best) {
        const CallPtr c = weak.lock();
        if (!c || m_call != c || c->state != QLatin1String("connecting")) return;
        if (!best && m_media->sendUdp()) {
            c->state = QStringLiteral("failed");
            m_ui->status(QStringLiteral("groupJoinRejected"));
            groupSendAnswer(*c, 3);
            std::weak_ptr<Call> weak = c;
            later(3000, [this, weak] {
                const CallPtr cur = weak.lock();
                if (cur && m_call == cur && cur->state != QLatin1String("ended")) {
                    groupFinish(0, QStringLiteral("groupJoinRejected"), false, false);
                }
            });
            return;
        }
        m_media->start(QStringLiteral("callee"), QString());
        c->state = QStringLiteral("connected");
        c->startedAt = wallNow();
        c->startedMono = now();
        groupSendAnswer(*c, 0);
        groupBroadcast();
        c->pingTimer = timer(int(c->pingMs), true, [this] { groupPing(); });
        groupStatus();
    });
}

void EngineCore::groupRejoin(const QJsonObject& d) {
    if (m_call) {
        m_ui->notice(QStringLiteral("groupJoinBusy"));
        return;
    }
    const double callId = jsOr0(num(d.value("callId")));
    const double hostCall = jsOr0(num(d.value("hostCall")));
    if (!m_groupEnabled || callId == 0 || hostCall == 0) {
        m_ui->close(QStringLiteral("groupJoinFailed"));
        return;
    }
    auto c = std::make_shared<Call>();
    c->group = true;
    c->role = QStringLiteral("callee");
    c->state = QStringLiteral("joining");
    c->callId = callId;
    c->hostCall = hostCall;
    c->groupId = jsOr0(num(d.value("groupId")));
    c->localUid = jsOr0(num(m_local.value("id")));
    c->callType = d.value("video").toBool() ? 1 : 0;
    c->title = strOr(d.value("groupName"), QStringLiteral("Cuộc gọi nhóm"));
    c->avatar = strOr(d.value("groupAvatar"));
    c->rejoin = true;
    m_call = c;
    send(QStringLiteral("update"), QStringLiteral("callState"), {{"state", "incall"}});
    UiOpen o;
    o.title = c->title;
    o.statusCode = QStringLiteral("connecting");
    o.avatar = c->avatar;
    o.video = c->callType == 1;
    o.group = true;
    o.selfAvatar = selfAvatar();
    m_ui->open(o);
    send(QStringLiteral("sendSignal"), 12043, signalling::groupJoinPayload(c->localUid, c->callId, c->hostCall, false, false));
}

void EngineCore::groupJoinResponse(const QJsonObject& data) {
    const CallPtr c = m_call;
    if (!c || !c->group || !c->rejoin || c->state != QLatin1String("joining")) return;
    QJsonObject r = data;
    const QJsonObject inner = js::parseMaybeJson(data.value(QStringLiteral("params")));
    for (auto it = inner.begin(); it != inner.end(); ++it) {
        if (!r.contains(it.key())) r.insert(it.key(), it.value());
    }
    const QJsonValue st = r.value(QStringLiteral("status"));
    if (r.value(QStringLiteral("failed")).toBool() || (js::truthy(st) && num(st) != 0)) {
        log(QStringLiteral("group join refused: %1").arg(str(st)));
        groupFinish(0, QStringLiteral("groupJoinFailed"), false);
        return;
    }
    const QJsonObject setting = js::parseMaybeJson(r.value(QStringLiteral("callSetting")));
    c->sessId = strOr(setting.value(QStringLiteral("session")), strOr(r.value(QStringLiteral("session"))));
    c->servers = setting.value(QStringLiteral("servers")).isArray() ? setting.value(QStringLiteral("servers")).toArray() : QJsonArray();
    c->config = js::parseMaybeJson(setting.value(QStringLiteral("zrtcConfig")));
    const double receiver = jsOr0(num(r.value(QStringLiteral("receiverId"))));
    if (receiver != 0) c->localUid = receiver;
    const double interval = jsOr0(num(r.value(QStringLiteral("interval"))));
    c->pingMs = interval != 0 ? (interval < 1000 ? interval * 1000 : interval) : 10000;
    if (str(c->sessId).isEmpty() || c->servers.isEmpty() || c->localUid == 0) {
        log(QStringLiteral("group join without session, servers or receiver id"));
        groupFinish(0, QStringLiteral("groupJoinFailed"), false);
        return;
    }
    c->state = QStringLiteral("incoming");
    groupAnswer(true);
}

void EngineCore::groupReject(const QString& why) {
    const CallPtr c = m_call;
    if (!c || !c->group || c->state != QLatin1String("incoming")) return;
    log(QStringLiteral("group reject: %1").arg(why));
    groupSendAnswer(*c, 3);
    groupFinish(0, QStringLiteral("groupDeclined"), false, false);
}

void EngineCore::groupSendAnswer(const Call& c, int status) {
    if (c.rejoin) return;
    send(QStringLiteral("sendSignal"), 12436,
         {{"callId", c.callId},
          {"data", jsonCpp(QJsonObject{{"callType", c.callType}, {"codec", ""}, {"extendData", ""}, {"groupId", c.groupId}, {"status", status}})},
          {"hostCall", c.hostCall},
          {"session", c.sessId},
          {"status", status}});
}

void EngineCore::groupCameraProfile() {
    const GroupVideoPlan* plan = m_media->videoPlan();
    if (plan && m_ui->rich()) {
        m_ui->setCameraEncode(QJsonObject{{"width", plan->encode.width},
                                          {"height", plan->encode.height},
                                          {"fps", plan->encode.fps},
                                          {"bitrate", double(plan->encode.bitrate)},
                                          {"keyMs", double(plan->encode.keyMs)}});
    }
    const QJsonObject cfg = m_call ? m_call->config : (m_media->hasParams() ? m_media->paramsConfig() : QJsonObject());
    const double envRes = js::number(QJsonValue(qEnvironmentVariable("ZCALL_SHARE_RES")));
    const double maxShort = qEnvironmentVariableIsSet("ZCALL_SHARE_RES") && envRes > 0 ? std::trunc(envRes) : 720;
    const double br = num(cfg.value("maxShrScreenBr"));
    const double kbps = br > 0 ? std::trunc(br) : 1500;
    if (m_ui->rich()) m_ui->setScreenEncode(QJsonObject{{"maxShort", maxShort}, {"bitrate", kbps * 1000}});
}

QJsonObject EngineCore::groupState(const Call& c) const {
    return QJsonObject{{"audioState", c.muted ? 1 : 0},
                       {"callId", c.callId},
                       {"callState", 3},
                       {"hostCall", c.hostCall},
                       {"userId", c.localUid},
                       {"videoState", c.cameraOn.value_or(false) ? 0 : 1}};
}

void EngineCore::groupGreet(double uid) {
    const CallPtr c = m_call;
    if (!c || !c->group || c->state != QLatin1String("connected")) return;
    if (uid == c->shareScreenId) return;
    if (c->greeted.contains(uid)) return;
    c->greeted.insert(uid);
    log(QStringLiteral("group: member %1 joined, our state again").arg(fmtNum(uid)));
    groupBroadcast();
    std::weak_ptr<Call> weak = c;
    later(2000, [this, weak] {
        if (weak.lock() && m_call == weak.lock()) groupBroadcast();
    });
}

void EngineCore::groupBroadcast() {
    const CallPtr c = m_call;
    if (c && c->group && c->state == QLatin1String("connected")) send(QStringLiteral("sendSignal"), 12098, groupState(*c));
}

void EngineCore::groupPing() {
    const CallPtr c = m_call;
    if (c && c->group && c->state == QLatin1String("connected")) send(QStringLiteral("sendSignal"), 12097, groupState(*c));
}

void EngineCore::groupMember(double uid, const MemberInfo& info) {
    const CallPtr c = m_call;
    if (!c || !c->group || uid == c->localUid || (c->shareScreenId != 0 && uid == c->shareScreenId)) return;
    const MemberKey key = MemberKey::ofUid(uid);
    std::optional<Member> m;
    if (Member* e = c->member(key)) m = *e;
    if (!m) m = takePlaceholder(*c, uid);
    Member next = m.value_or(Member{});
    if (!m) {
        next.name = QString();
        next.avatar = QString();
        next.state = QString();
    }
    const QString prevState = next.state;
    if (info.state) next.state = *info.state;
    const bool ringingNow = next.state == QLatin1String("ringing") || next.state == QLatin1String("calling");
    if (!ringingNow) next.ringSince = 0;
    else if (prevState != next.state) next.ringSince = now();
    if (info.muted) next.muted = *info.muted;
    if (info.camOff) next.camOff = *info.camOff;
    if (next.name.isEmpty()) {
        if (const Call::InvitePartner* p = invitePartnerFor(*c, uid)) {
            next.name = p->name;
            next.avatar = p->avatar;
        }
    }
    c->setMember(key, next);
    if (info.state && *info.state == QLatin1String("incall")) {
        c->member(key)->joined = true;
        c->answered = true;
        if (c->ringTimer) {
            c->ringTimer->stop();
            c->ringTimer->deleteLater();
            c->ringTimer = nullptr;
        }
    }
    groupStatus();
}

void EngineCore::groupRinging(const QVector<double>& uids) {
    const CallPtr c = m_call;
    if (!c || !c->group || !c->invitePartners) return;
    if (applyRinging(*c, uids)) groupStatus();
}

void EngineCore::groupMembersToUi() {
    const CallPtr c = m_call;
    if (!c || !c->group || !m_ui->rich()) return;
    QJsonArray list;
    for (const auto& [k, m] : c->members) {
        if (m.state != QLatin1String("incall") && m.state != QLatin1String("ringing") && m.state != QLatin1String("calling")) continue;
        if (c->shareScreenId != 0 && k.numeric && k.uid == c->shareScreenId) continue;
        list.append(QJsonObject{{"src", k.toJson()}, {"name", m.name}, {"avatar", m.avatar}, {"muted", m.muted}, {"camOff", m.camOff}, {"state", m.state}});
    }
    const QString key = QString::fromUtf8(jsonStringify(list));
    if (key == c->membersKey && !c->membersKey.isEmpty()) return;
    c->membersKey = key;
    m_ui->members(list);
}

void EngineCore::groupMemberIn(double uid) {
    const CallPtr c = m_call;
    if (!c || !c->group || uid == c->localUid || (c->shareScreenId != 0 && uid == c->shareScreenId)) return;
    const Member* m = c->member(MemberKey::ofUid(uid));
    if (!m || m->state != QLatin1String("incall")) groupMember(uid, MemberInfo{QStringLiteral("incall"), std::nullopt, std::nullopt});
}

void EngineCore::groupRoster(const QVector<uint32_t>& uids) {
    const CallPtr c = m_call;
    if (!c || !c->group) return;
    QVector<double> inRoom;
    for (uint32_t u : uids)
        if (!inRoom.contains(double(u))) inRoom.push_back(double(u));
    for (double uid : inRoom) {
        if (uid == c->localUid || (c->shareScreenId != 0 && uid == c->shareScreenId)) continue;
        const Member* m = c->member(MemberKey::ofUid(uid));
        if (!m || m->state != QLatin1String("incall")) groupGreet(uid);
        groupMember(uid, MemberInfo{QStringLiteral("incall"), std::nullopt, std::nullopt});
    }
    for (auto& [k, m] : c->members)
        if (m.state == QLatin1String("incall") && !(k.numeric && inRoom.contains(k.uid))) m.state = QStringLiteral("left");
    groupStatus();
    groupCheckEmpty(QStringLiteral("roster"));
}

void EngineCore::groupMemberLeft(double uid, const QString& why) {
    const CallPtr c = m_call;
    if (!c || !c->group || uid == c->localUid || (c->shareScreenId != 0 && uid == c->shareScreenId)) return;
    std::optional<Member> m;
    if (Member* e = c->member(MemberKey::ofUid(uid))) m = *e;
    else if (Member* s = c->member(MemberKey::ofStr(fmtNum(uid)))) m = *s;
    if (!m || m->state == QLatin1String("left")) return;
    log(QStringLiteral("group member left: %1 %2").arg(fmtNum(uid), why));
    Member next = *m;
    next.state = QStringLiteral("left");
    c->setMember(MemberKey::ofUid(uid), next);
    groupStatus();
    groupCheckEmpty(why);
}

void EngineCore::groupPresence(const QJsonArray& partners) {
    const CallPtr c = m_call;
    if (!c || !c->group) return;
    constexpr double kNoAnswerMs = 50000;
    constexpr double kFreshRingMs = 10000;
    const double t = now();
    QVector<double> present;
    QHash<double, QString> refused;
    for (const QJsonValue& v : partners) {
        const QJsonObject p = v.toObject();
        const double state = num(p.value("callState"));
        if (state == 3) present.push_back(num(p.value("userId")));
        else if (state == 5 || state == 6) refused.insert(jsOr0(num(p.value("userId"))), memberStateCode(p.value("callState")));
    }
    QVector<std::pair<double, QString>> absent;
    std::vector<std::pair<MemberKey, QString>> gone;
    for (auto& [k, m] : c->members) {
        if (memberWaiting(m)) {
            const double waited = m.ringSince > 0 ? t - m.ringSince : 0;
            if (k.numeric && m.ringSince <= 0) m.ringSince = t;
            else if (waited >= kNoAnswerMs) gone.emplace_back(k, QStringLiteral("memberNoAnswer"));
            else if (k.numeric && waited >= kFreshRingMs && refused.contains(k.uid)) gone.emplace_back(k, refused.value(k.uid));
            continue;
        }
        if (!k.numeric) continue;
        if (m.state == QLatin1String("incall") && !partners.isEmpty() && !present.contains(k.uid))
            absent.append({k.uid, m.name});
    }
    for (const auto& [key, code] : gone) groupMemberGone(key, code);
    for (const auto& [uid, name] : absent) groupMemberLeft(uid, QStringLiteral("roster"));
}

void EngineCore::groupCheckEmpty(const QString& why) {
    const CallPtr c = m_call;
    if (!c || !c->group || c->state != QLatin1String("connected")) return;
    for (const auto& [k, m] : c->members) {
        if (m.state != QLatin1String("incall") && m.state != QLatin1String("ringing") && m.state != QLatin1String("calling")) continue;
        if (c->shareScreenId != 0 && k.numeric && k.uid == c->shareScreenId) continue;
        return;
    }
    log(QStringLiteral("group call: nobody left %1").arg(why));
    groupHangup(QStringLiteral("alone"));
}

void EngineCore::groupStatus() {
    const CallPtr c = m_call;
    if (!c || !c->group || (c->state != QLatin1String("connected") && c->state != QLatin1String("calling"))) return;
    groupMembersToUi();
    QJsonArray names;
    bool hasRinging = false;
    for (const auto& [k, m] : c->members) {
        if (m.state == QLatin1String("ringing")) hasRinging = true;
        if (m.state != QLatin1String("incall")) continue;
        if (c->shareScreenId != 0 && k.numeric && k.uid == c->shareScreenId) continue;
        names.append(m.name.isEmpty() ? QJsonValue(QJsonValue::Null) : QJsonValue(m.name));
    }
    const QString waiting = c->role == QLatin1String("caller") && !c->answered
                                ? (hasRinging ? QStringLiteral("groupRinging") : QStringLiteral("groupCalling"))
                                : QStringLiteral("groupWaitingOthers");
    const QString code = !names.isEmpty() ? QStringLiteral("groupParticipants") : waiting;
    const QJsonObject params = !names.isEmpty() ? QJsonObject{{"count", names.size() + 1}, {"names", names}} : QJsonObject();
    const QString key = code + QString::fromUtf8(QJsonDocument(params).toJson(QJsonDocument::Compact));
    if (!c->hasStatusText || key != c->statusText) {
        c->hasStatusText = true;
        c->statusText = key;
        const double since = c->answered && !names.isEmpty() ? c->startedAt : 0;
        m_ui->status(code, since, params);
    }
    groupInviteToUi();
}

void EngineCore::groupEnded(const QString& why) {
    const CallPtr c = m_call;
    if (!c || !c->group || c->state == QLatin1String("ended")) return;
    log(QStringLiteral("group call ended by the server: %1").arg(why));
    groupFinish(c->state == QLatin1String("connected") ? 50 : 0,
                why == QLatin1String("kicked") ? QStringLiteral("groupKicked") : QStringLiteral("groupEnded"));
}

void EngineCore::groupHangup(const QString& why) {
    const CallPtr c = m_call;
    if (!c || c->state == QLatin1String("ended")) return;
    if (c->state == QLatin1String("incoming")) {
        groupReject(why);
        return;
    }
    if (c->role == QLatin1String("caller") && !c->answered) {
        groupCancel(why);
        return;
    }
    groupFinish(c->state == QLatin1String("connected") ? 50 : 0, QString());
}

void EngineCore::groupCancel(const QString& why) {
    const CallPtr c = m_call;
    log(QStringLiteral("group call cancelled: %1").arg(why));
    if (c->hostCall != 0) {
        send(QStringLiteral("sendSignal"), 12437,
             {{"callId", c->callId},
              {"data", jsonCpp(QJsonObject{{"callType", c->callType}, {"duration", 0}, {"extraData", ""}, {"groupId", c->groupId}})},
              {"hostCall", c->hostCall}});
    }
    groupFinish(0, why == QLatin1String("no-answer") ? QStringLiteral("groupNoAnswer") : QStringLiteral("groupCancelled"), false, true);
}


void EngineCore::groupFinish(int status, const QString& closeCode, bool emitSignals, bool emitBubble) {
    const CallPtr c = m_call;
    if (!c || c->state == QLatin1String("ended")) return;
    const bool connected = c->state == QLatin1String("connected");
    c->state = QStringLiteral("ended");
    clearCallTimers(*c);
    const MediaStats stats = connected ? m_media->stats().value_or(MediaStats{}) : MediaStats{};
    m_media->stop();
    const double duration = connected ? double(std::llround((now() - c->startedMono) / 1000.0)) : 0;
    if (emitSignals && connected) {
        send(QStringLiteral("sendSignal"), 12438,
             {{"callId", c->callId},
              {"data", jsonCpp(QJsonObject{{"callType", c->callType}, {"duration", duration}, {"extraData", ""}, {"groupId", c->groupId}, {"status", 0}})},
              {"hostCall", c->hostCall}});
        const QJsonObject stat{{"Codec", QJsonArray{"opus/16000/1", "20"}}, {"RxTotalPkt", stats.rx}, {"TxTotalPkt", stats.tx}, {"sysInfo", "native-engine"}};
        send(QStringLiteral("sendSignal"), 12446,
             {{"callId", c->callId},
              {"callType", c->callType},
              {"data", QString::fromUtf8(jsonStringify(stat))},
              {"duration", duration},
              {"hostCall", c->hostCall},
              {"joinTime", c->startedAt},
              {"status", status}});
    }
    const QString groupKey = !c->groupIdStr.isEmpty() ? c->groupIdStr : (c->groupId != 0 ? fmtNum(c->groupId) : QString());
    if (emitBubble && !groupKey.isEmpty()) {
        send(QStringLiteral("update"), QStringLiteral("bubble"),
             {{"duration", duration}, {"partnerId", groupKey}, {"role", c->role == QLatin1String("caller")}, {"group", true}});
    }
    send(QStringLiteral("update"), QStringLiteral("callState"), {{"state", "free"}});
    if (!closeCode.isEmpty()) m_ui->close(closeCode);
    else if (connected) m_ui->close(QStringLiteral("endedWithDuration"), QJsonObject{{"duration", duration}});
    else m_ui->close(QStringLiteral("ended"));
    m_call.reset();
}

}

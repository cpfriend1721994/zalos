// SPDX-License-Identifier: BSD-3-Clause
#include "engine_core.h"
#include "engine_internal.h"

#include "group_invites.h"

#include "js.h"
#include "json_cpp.h"
#include "log.h"

#include <QJsonDocument>
#include <QRandomGenerator>
#include <QTimer>

#include <algorithm>
#include <cmath>
#include <utility>

namespace zcall {

using namespace internal;

namespace {

constexpr double kEndedCallTtlMs = 60000;
constexpr size_t kMaxEndedCalls = 256;
constexpr size_t kMaxMemberVideos = 64;
const QString kCodec = QStringLiteral("[{\"dynamicFptime\":0,\"frmPtime\":20,\"name\":\"opus/16000/1\",\"payload\":112}]\n");

const int kCallSetupTimeoutMs = envMs("ZCALL_SETUP_TIMEOUT_MS", 15000);
const int kRingTimeoutMs = ringTimeoutMs();

bool hasVideo(const Call& c) { return isNum(c.type, 3) || c.videoUpgraded; }

}

Member* Call::member(const MemberKey& k) {
    for (auto& e : members)
        if (e.first == k) return &e.second;
    return nullptr;
}

void Call::setMember(const MemberKey& k, const Member& m) {
    if (Member* existing = member(k)) {
        *existing = m;
        return;
    }
    members.push_back({k, m});
}

bool Call::removeMember(const MemberKey& k) {
    for (auto it = members.begin(); it != members.end(); ++it)
        if (it->first == k) {
            members.erase(it);
            return true;
        }
    return false;
}

void HeadlessUi::incoming(const UiIncoming&, AcceptFn onAccept, RejectFn) {
    if (qEnvironmentVariableIsSet("ZCALL_AUTO_ANSWER") && !qEnvironmentVariable("ZCALL_AUTO_ANSWER").isEmpty())
        QTimer::singleShot(100, [onAccept] { onAccept(false); });
}

EngineCore::EngineCore(EmitFn sendFn, MediaBackend* media, CallUi* ui, bool group, QObject* parent)
    : QObject(parent), m_emit(std::move(sendFn)), m_media(media), m_ui(ui), m_groupEnabled(group) {
    setClock(systemClock());
    m_random = [] { return QRandomGenerator::global()->generateDouble(); };
    m_ui->setListener(this);
    m_media->setListener(this);
}

EngineCore::~EngineCore() = default;

void EngineCore::setClock(const EngineClock& clock) {
    m_now = clock.monotonic;
    m_wall = clock.wall;
    m_media->setClock(clock);
}

double EngineCore::newCallId() const { return 1000000000 + std::floor(m_random() * (2147483647.0 - 1000000000.0)); }

void EngineCore::send(const QString& type, const QJsonValue& command, const QJsonObject& data) {
    m_emit(QJsonObject{{QStringLiteral("type"), type}, {QStringLiteral("command"), command}, {QStringLiteral("data"), data}});
}

void EngineCore::log(const QString& line) const { zlog(line); }

void EngineCore::later(int ms, std::function<void()> fn) { QTimer::singleShot(ms, this, std::move(fn)); }

QTimer* EngineCore::timer(int ms, bool repeat, std::function<void()> fn) {
    auto* t = new QTimer(this);
    t->setSingleShot(!repeat);
    t->setInterval(ms);
    connect(t, &QTimer::timeout, this, std::move(fn));
    t->start();
    return t;
}

QString EngineCore::selfAvatar() const { return strOr(m_local.value(QStringLiteral("avatar"))); }

void EngineCore::start() { send(QStringLiteral("update"), QStringLiteral("native-ready"), {}); }

void EngineCore::onZaloFrame(const QJsonObject& f) {
    const QJsonValue dv = f.value(QStringLiteral("data"));
    const QJsonObject data = dv.isObject() ? dv.toObject() : QJsonObject();
    const QString type = f.value(QStringLiteral("type")).toString();
    const QJsonValue command = f.value(QStringLiteral("command"));
    if (type == QLatin1String("update")) return onUpdate(str(command), data);
    if (type == QLatin1String("request")) return onRequest(str(command), data);
    if (type == QLatin1String("control")) return onControl(data.value(QStringLiteral("act")), data);
    if (type == QLatin1String("recvSignal")) return onRecvSignal(str(command), data);
    if (type == QLatin1String("response")) {
        if (command.toString() == QLatin1String("getAliasName")) onAliasName(data);
        return;
    }
    log(QStringLiteral("unhandled type %1 %2").arg(str(f.value(QStringLiteral("type"))), str(command)));
}

void EngineCore::onUpdate(const QString& command, const QJsonObject& data) {
    if ((command == QLatin1String("init") || command == QLatin1String("updateLocal")) &&
        js::truthy(data.value(QStringLiteral("local")))) {
        const QJsonObject l = data.value(QStringLiteral("local")).toObject();
        for (auto it = l.begin(); it != l.end(); ++it) m_local.insert(it.key(), it.value());
    }
}

void EngineCore::onRequest(const QString& command, const QJsonObject& data) {
    if (command == QLatin1String("makeCall")) return makeCall(data);
    if (command == QLatin1String("joinGroup")) return groupRejoin(data);
    if (command == QLatin1String("endCall")) return hangup(QStringLiteral("zalo"));
    if (command == QLatin1String("listDevice") || command == QLatin1String("ping") || command == QLatin1String("hide")) return;
    log(QStringLiteral("unhandled request %1").arg(command));
}

void EngineCore::makeCall(const QJsonObject& data) {
    if (m_call) {
        log(QStringLiteral("makeCall while in a call; ignored"));
        return;
    }
    const QJsonValue type = data.value(QStringLiteral("type"));
    if (isNum(type, 5) || isNum(type, 6) || js::truthy(data.value(QStringLiteral("groupInfo")))) {
        const QJsonObject g = data.value(QStringLiteral("groupInfo")).toObject();
        if (m_groupEnabled) {
            groupOutgoing(data);
            return;
        }
        send(QStringLiteral("response"), QStringLiteral("show"), {{"error", 0}, {"extendData", "success"}});
        send(QStringLiteral("update"), QStringLiteral("callState"), {{"state", "free"}});
        groupNotSupported(strOr(g.value("name"), strOr(g.value("groupName"), QStringLiteral("Gọi nhóm"))), strOr(g.value("avatar")));
        return;
    }
    const QJsonValue partners = data.value(QStringLiteral("partner"));
    const QJsonObject partner = partners.isArray() ? partners.toArray().at(0).toObject() : QJsonObject();
    auto c = std::make_shared<Call>();
    c->role = QStringLiteral("caller");
    c->peerId = strOr(partner.value("id"));
    c->peerName = strOr(partner.value("name"));
    c->avatar = strOr(partner.value("avatar"));
    c->type = type;
    c->callId = newCallId();
    c->state = QStringLiteral("calling");
    m_call = c;
    send(QStringLiteral("update"), QStringLiteral("callState"), {{"state", "incall"}});
    send(QStringLiteral("response"), QStringLiteral("show"), {{"error", 0}, {"extendData", "success"}});
    send(QStringLiteral("sendSignal"), 401, {{"callId", c->callId}, {"calleeId", c->peerId}, {"codec", "[]\n"}, {"type", c->type}});
    if (isNum(c->type, 3)) camMic();
    UiOpen o;
    o.title = c->peerName.isEmpty() ? QStringLiteral("Zalo") : c->peerName;
    o.statusCode = QStringLiteral("calling");
    o.avatar = c->avatar;
    o.video = isNum(c->type, 3);
    o.selfAvatar = selfAvatar();
    m_ui->open(o);
    if (!c->peerId.isEmpty()) send(QStringLiteral("request"), QStringLiteral("getAliasName"), {{"noisedId", c->peerId}});
    setCallTimeout(c, kCallSetupTimeoutMs);
}

void EngineCore::setCallTimeout(const CallPtr& c, int ms) {
    if (c->ringTimer) {
        c->ringTimer->stop();
        c->ringTimer->deleteLater();
        c->ringTimer = nullptr;
    }
    std::weak_ptr<Call> weak = c;
    c->ringTimer = timer(ms, false, [this, weak] {
        const CallPtr c = weak.lock();
        if (!c || m_call != c || c->state == QLatin1String("connected") || c->state == QLatin1String("ended")) return;
        const bool unreachable = c->state == QLatin1String("calling");
        log(QStringLiteral("outgoing call: %1 (timeout)").arg(unreachable ? QStringLiteral("unreachable / no network") : QStringLiteral("no answer")));
        const QString closeCode = unreachable ? QStringLiteral("recipientUnreachable") : QStringLiteral("recipientNoAnswer");
        m_ui->status(closeCode);
        send(QStringLiteral("sendSignal"), 405,
             {{"callId", c->callId}, {"callType", isNum(c->type, 3) ? 1 : 0}, {"status", 0}, {"toId", c->peerId}});
        finish(103, closeCode);
    });
}

void EngineCore::onAliasName(const QJsonObject& d) {
    const CallPtr c = m_call;
    const QString alias = strOr(d.value(QStringLiteral("aliasName"))).trimmed();
    if (!c || c->group || alias.isEmpty() || strOr(d.value(QStringLiteral("noisedId"))) != c->peerId || alias == c->peerName) return;
    c->peerName = alias;
    log(QStringLiteral("alias name for the peer received"));
    if (m_ui->rich()) m_ui->rename(alias);
}

void EngineCore::screenShare(bool on) {
    const CallPtr c = m_call;
    if (!c || c->state != QLatin1String("connected")) return;
    c->sharing = on;
    log(QStringLiteral("screen share %1").arg(on ? QStringLiteral("on") : QStringLiteral("off")));
    if (c->group) {
        if (!on) m_media->stopShare();
        if (on && c->shareScreenId > 0) m_media->startShare(js::toUint32(c->shareScreenId));
        const QJsonObject st = groupState(*c);
        send(QStringLiteral("sendSignal"), 12044,
             {{"audioState", st.value("audioState")},
              {"callId", c->callId},
              {"data", jsonCpp(QJsonObject{{"shareScreenId", c->shareScreenId}})},
              {"hostCall", c->hostCall},
              {"status", on ? 1 : 0},
              {"userId", c->localUid},
              {"videoState", st.value("videoState")}});
        return;
    }
    send(QStringLiteral("sendSignal"), 12064, {{"callId", c->callId}, {"status", on ? 1 : 0}, {"uidTo", c->peerId}});
    send(QStringLiteral("sendSignal"), 12065, signalling::peerCallPayload(c->callId, c->peerId, on ? 1 : 0));
}

void EngineCore::groupNotSupported(const QString& title, const QString& avatar) {
    const QString code = QStringLiteral("groupUnsupported");
    log(QStringLiteral("group call: not supported"));
    UiOpen o;
    o.title = title;
    o.statusCode = code;
    o.avatar = avatar;
    m_ui->open(o);
    later(3000, [this, code] {
        if (!m_call) m_ui->close(code);
    });
}

void EngineCore::incomingGroupNotice(const QJsonObject& d) {
    log(QStringLiteral("incoming group call %1 (cannot be answered here)").arg(str(d.value("id"))));
    if (m_call) return;
    auto notice = std::make_shared<int>(0);
    m_groupNotice = notice;
    std::weak_ptr<int> weak = notice;
    auto dismiss = [this, weak] {
        const auto n = weak.lock();
        if (!n || m_groupNotice != n) return;
        m_groupNotice.reset();
        if (!m_call) m_ui->close(QStringLiteral("groupCallIgnored"));
    };
    UiIncoming o;
    o.title = strOr(d.value("groupName"), QStringLiteral("Cuộc gọi nhóm"));
    o.statusCode = QStringLiteral("incomingGroupUnsupported");
    o.statusParams = QJsonObject{{"inviter", strOr(d.value("Dname"))}};
    o.inviter = strOr(d.value("Dname"));
    o.avatar = strOr(d.value("groupAvatar"), strOr(d.value("avatar")));
    o.noAnswer = true;
    m_ui->incoming(o, [dismiss](bool) { dismiss(); }, [dismiss](const QString&) { dismiss(); });
    later(45000, dismiss);
}

void EngineCore::camMic(std::optional<bool> camOn) {
    const CallPtr c = m_call;
    if (!c) return;
    if (camOn) c->camReported = *camOn;
    const int cam = c->camReported ? 1 : 0;
    if (c->group) {
        c->cameraOn = cam == 1;
        m_media->setGroupCamera(cam == 1);
        log(QStringLiteral("group camera %1").arg(*c->cameraOn ? QStringLiteral("on") : QStringLiteral("off")));
        if (c->state == QLatin1String("connected")) groupBroadcast();
        return;
    }
    send(QStringLiteral("sendSignal"), 12006,
         {{"callId", c->callId}, {"calleeId", c->peerId}, {"data", ""}, {"isOnCam", cam}, {"isOnMic", -1}});
}

void EngineCore::micState(bool micOn) {
    const CallPtr c = m_call;
    if (!c || c->state != QLatin1String("connected")) return;
    send(QStringLiteral("sendSignal"), 12006,
         {{"callId", c->callId}, {"calleeId", c->peerId}, {"data", ""}, {"isOnCam", -1}, {"isOnMic", micOn ? 0 : 1}});
}

void EngineCore::onControl(const QJsonValue& actv, const QJsonObject& data) {
    const CallPtr c = m_call;
    const QJsonValue dv = data.value(QStringLiteral("data"));
    const QJsonObject d = dv.isObject() ? dv.toObject() : QJsonObject();
    const QString act = actv.isString() ? actv.toString() : QString();
    if (actv.isString() && act.startsWith(QLatin1String("group_"))) {
        if (m_groupEnabled) {
            onGroupControl(act, d);
        } else if (act == QLatin1String("group_request")) {
            incomingGroupNotice(d);
        } else if (m_groupNotice) {
            m_groupNotice.reset();
            m_ui->close(QStringLiteral("groupCallIgnored"));
        }
        return;
    }
    QJsonValue callId = d.value(QStringLiteral("callId"));
    if (js::nullish(callId)) callId = d.value(QStringLiteral("id"));
    if (js::nullish(callId)) callId = data.value(QStringLiteral("callId"));
    if (js::nullish(callId)) callId = data.value(QStringLiteral("id"));
    const QString callIdStr = str(callId);
    const bool hasId = !js::nullish(callId) && !callIdStr.isEmpty() && callIdStr != QLatin1String("0");
    const bool otherCall = c && hasId && callIdStr != fmtNum(c->callId);
    if (act == QLatin1String("request")) return incoming(d);
    if (act == QLatin1String("ring_ring")) {
        if (c && c->state == QLatin1String("calling")) {
            c->state = QStringLiteral("ringing");
            m_ui->status(QStringLiteral("ringing"));
            setCallTimeout(c, kRingTimeoutMs);
        }
        return;
    }
    if (act == QLatin1String("answer")) {
        if (hasId) rememberEndedCall(callId);
        if (otherCall) return;
        if (c && c->state == QLatin1String("incoming")) {
            log(QStringLiteral("incoming call handled on another device (answer)"));
            finish(0, QString(), false);
            return;
        }
        if (!c || c->role != QLatin1String("caller") || c->state == QLatin1String("connected")) return;
        const QJsonObject params = js::parseMaybeJson(d.value(QStringLiteral("params")));
        const QJsonValue sv = js::truthy(d.value("status")) ? d.value("status") : params.value("status");
        const double sd = js::truthy(sv) ? num(sv) : 0;
        if (sd != 0) {
            log(QStringLiteral("peer declined, answer status %1").arg(fmtNum(sd)));
            finish(160, sd == 3 ? QStringLiteral("recipientDeclined") : QStringLiteral("recipientUnreachable"));
            return;
        }
        connectCaller(strOr(params.value(QStringLiteral("rtpSerIp"))));
        return;
    }
    if (act == QLatin1String("end_call") || act == QLatin1String("endcall") || act == QLatin1String("cancel")
        || act == QLatin1String("reject") || act == QLatin1String("busy")) {
        if (hasId) rememberEndedCall(callId);
        if (otherCall) return;
        if (c && c->state == QLatin1String("incoming")) {
            log(QStringLiteral("incoming call ended before answer: %1").arg(act));
            finish(0, QString(), false);
            return;
        }
        peerEnded(act);
        return;
    }
    if (act == QLatin1String("answer_ack")) return;
    const signalling::PeerAct peerAct = signalling::classifyPeerAct(act);
    if (peerAct != signalling::PeerAct::Unknown) {
        if (c && !otherCall) onPeerSignal(peerAct, c);
        return;
    }
    if (act == QLatin1String("onoff_camera") || act == QLatin1String("mute_audio") || act == QLatin1String("share_screen")) {
        if (!c || (js::truthy(d.value("callId")) && str(d.value("callId")) != fmtNum(c->callId))) return;
        const QJsonObject p = js::parseMaybeJson(d.value(QStringLiteral("params")));
        const double type = num(p.contains("type") ? p.value("type") : p.value("status"));
        if (act == QLatin1String("onoff_camera")) c->peerCamOff = type == 0;
        else if (act == QLatin1String("mute_audio")) c->peerMuted = type == 1;
        else {
            c->peerSharing = type == 1;
            log(QStringLiteral("peer share_screen %1").arg(QString::fromUtf8(jsonStringify(p))));
        }
        if (m_ui->rich()) m_ui->peer(c->peerCamOff, c->peerMuted, c->peerSharing);
        return;
    }
    log(QStringLiteral("unhandled control %1").arg(str(actv)));
}

void EngineCore::rememberEndedCall(const QJsonValue& callId) {
    const double id = num(callId);
    if (!std::isfinite(id) || id != std::trunc(id) || std::fabs(id) > 9007199254740991.0 || id <= 0) return;
    pruneEndedCalls();
    m_endedCalls.erase(std::remove_if(m_endedCalls.begin(), m_endedCalls.end(), [id](const auto& e) { return e.first == id; }),
                       m_endedCalls.end());
    m_endedCalls.push_back({id, now()});
    if (m_endedCalls.size() > kMaxEndedCalls) m_endedCalls.erase(m_endedCalls.begin());
}

void EngineCore::pruneEndedCalls() {
    const double cutoff = now() - kEndedCallTtlMs;
    while (!m_endedCalls.empty() && m_endedCalls.front().second <= cutoff) m_endedCalls.erase(m_endedCalls.begin());
}

bool EngineCore::isEndedCall(double id) {
    return std::any_of(m_endedCalls.begin(), m_endedCalls.end(), [id](const auto& e) { return e.first == id; });
}

void EngineCore::incoming(const QJsonObject& d) {
    pruneEndedCalls();
    if (isEndedCall(num(d.value("callId")))) {
        log(QStringLiteral("incoming request for an ended call; ignored"));
        return;
    }
    if (m_call) {
        log(QStringLiteral("incoming call while in a call; ignored"));
        return;
    }
    m_groupNotice.reset();
    const QJsonObject params = js::parseMaybeJson(d.value("params"));
    const QJsonObject ext = js::parseMaybeJson(params.value("extendData"));
    const QJsonValue sa = ext.value("serverAddr");
    const QJsonObject addr = sa.isArray() ? sa.toArray().at(0).toObject() : QJsonObject();
    auto c = std::make_shared<Call>();
    c->role = QStringLiteral("callee");
    c->peerId = strOr(d.value("uidN"));
    c->peerUid = jsOr0(num(d.value("uidFrom")));
    c->localUid = jsOr0(num(d.value("uidTo")));
    c->peerName = strOr(params.value("Dname"));
    c->avatar = strOr(params.value("avatar"));
    c->type = isNum(ext.value("callType"), 1) ? 3 : 1;
    c->callId = num(d.value("callId"));
    c->sessId = js::truthy(d.value("session")) ? d.value("session") : params.value("sessId");
    c->server.insert("rtpaddr", d.value("rtpAddress"));
    c->server.insert("rtcpaddr", d.value("rtcpAddress"));
    c->server.insert("rtpIPv6", strOr(addr.value("rtpIPv6")));
    c->server.insert("rtcpIPv6", strOr(addr.value("rtcpIPv6")));
    c->config = js::truthy(params.value("zrtc_config")) ? params.value("zrtc_config").toObject() : QJsonObject();
    c->p2p = ext.value("p2p").isArray() ? ext.value("p2p").toArray() : QJsonArray();
    c->state = QStringLiteral("incoming");
    m_call = c;
    send(QStringLiteral("update"), QStringLiteral("callState"), {{"state", "incall"}});
    send(QStringLiteral("request"), QStringLiteral("getAliasName"), {{"noisedId", c->peerId}});
    send(QStringLiteral("sendSignal"), 407, {{"callId", c->callId}, {"callerId", c->peerId}});
    UiIncoming o;
    o.title = c->peerName.isEmpty() ? QStringLiteral("Zalo") : c->peerName;
    o.statusCode = isNum(c->type, 3) ? QStringLiteral("incomingVideo") : QStringLiteral("incomingVoice");
    o.avatar = c->avatar;
    o.video = isNum(c->type, 3);
    o.selfAvatar = selfAvatar();
    m_ui->incoming(o, [this](bool camStartOff) { answer(camStartOff); }, [this](const QString& why) { reject(why); });
}

void EngineCore::answer(bool camStartOff) {
    const CallPtr c = m_call;
    if (!c || c->role != QLatin1String("callee") || c->state != QLatin1String("incoming")) return;
    if (camStartOff) c->cameraOff = true;
    c->state = QStringLiteral("connected");
    c->startedAt = wallNow();
    c->startedMono = now();
    send(QStringLiteral("request"), QStringLiteral("action"), {{"id", 5}});
    NegotiatedParams p;
    p.muted = c->muted;
    p.speakerOff = c->speakerOff;
    p.servers = QJsonArray{c->server};
    p.config = c->config;
    p.srtpMode = c->config.value("srtpMode");
    p.sessId = js::truthy(c->sessId) ? str(c->sessId) : QString();
    p.callId = c->callId;
    p.role = c->role;
    p.localUid = c->localUid;
    p.peerUid = c->peerUid;
    p.p2pCandidates = c->p2p;
    m_media->onNegotiated(p);
    m_ui->setPlainMedia(plainGroupMedia(p));
    m_ui->status(QStringLiteral("connecting"));
    std::weak_ptr<Call> weak = c;
    m_media->prepare(QStringLiteral("callee"), [this, weak](std::optional<InitReply> best) {
        const CallPtr c = weak.lock();
        if (!c || m_call != c || c->state == QLatin1String("ended")) return;
        const QJsonArray p2p = m_media->hasLocalCandidates()
                                   ? m_media->localCandidates(best ? best->publicAddr : std::nullopt)
                                   : QJsonArray();
        QJsonObject extra{{"numServers", 0}, {"p2p", p2p}, {"sP2P", 1}, {"select2side", 1}, {"supportCallBusy", 0}};
        QJsonObject data{{"callId", c->callId},
                         {"callerId", c->peerId},
                         {"codec", kCodec},
                         {"extendData", jsonCpp(extendData(*c, c->server, std::nullopt, extra))},
                         {"session", c->sessId},
                         {"status", 0}};
        data.insert("rtcpAddress", c->server.value("rtcpaddr"));
        data.insert("rtpAddress", c->server.value("rtpaddr"));
        send(QStringLiteral("sendSignal"), 402, data);
        if (!best && m_media->sendUdp()) {
            m_ui->status(QStringLiteral("serverUnreachable"));
            hangup(QStringLiteral("no-server"));
            return;
        }
        m_media->start(QStringLiteral("callee"), strOr(c->server.value("rtpaddr")));
        m_ui->status(QStringLiteral("connected"), c->startedAt);
        if (c->cameraOff) camMic(false);
        if (c->muted || c->held) micState(false);
    });
}

void EngineCore::reject(const QString& why) {
    const CallPtr c = m_call;
    if (!c || c->role != QLatin1String("callee") || c->state != QLatin1String("incoming")) return;
    log(QStringLiteral("reject: %1").arg(why));
    if (why == QLatin1String("no-device")) {
        finish(0, QString(), false);
        return;
    }
    send(QStringLiteral("request"), QStringLiteral("action"), {{"id", 8}});
    send(QStringLiteral("sendSignal"), 402,
         {{"callId", c->callId},
          {"callerId", c->peerId},
          {"codec", "[]\n"},
          {"extendData", "{}\n"},
          {"rtcpAddress", ""},
          {"rtpAddress", ""},
          {"session", c->sessId},
          {"status", 3}});
    finish(160);
}

void EngineCore::requestKeyFrame(const QString& why) {
    const CallPtr c = m_call;
    if (!c || c->state != QLatin1String("connected") || !m_ui->rich()) return;
    const double t = now();
    if (c->keyAskedAt != 0 && t - c->keyAskedAt < 500) return;
    c->keyAskedAt = t;
    if (why != QLatin1String("start")) log(QStringLiteral("key frame requested: %1").arg(why));
    m_ui->requestKeyFrame();
}

void EngineCore::askPeerKey(const QString& why, const QJsonValue& src) {
    const CallPtr c = m_call;
    if (!c || c->state != QLatin1String("connected")) return;
    m_media->requestPeerKeyFrame(why, src);
}

void EngineCore::noteVideoRx(Call& c) {
    const double t = now();
    if (!c.hasVideoRx) {
        c.hasVideoRx = true;
        c.videoRxSince = t;
        c.videoRxFrames = 0;
        c.videoRxTotal = 0;
    }
    ++c.videoRxFrames;
    ++c.videoRxTotal;
    if (t - c.videoRxSince < 5000) return;
    const AssemblerStats& s = c.video->stats;
    log(QStringLiteral("video rx: %1 fps, %2 frames, %3 key, %4 gaps, %5 dropped")
            .arg(js::toFixed1(c.videoRxFrames * 1000.0 / (t - c.videoRxSince)))
            .arg(c.videoRxTotal)
            .arg(s.keys)
            .arg(s.gaps)
            .arg(s.dropped));
    c.videoRxSince = t;
    c.videoRxFrames = 0;
}

void EngineCore::noteMemberRx(MemberVideo& v, uint32_t uid) {
    const double t = now();
    if (v.since == 0) v.since = t;
    ++v.frames;
    if (t - v.since < 5000) return;
    const AssemblerStats& s = v.assembler->stats;
    QStringList nal;
    for (const auto& [type, n] : v.assembler->nalBytes) nal << QStringLiteral("%1:%2k").arg(type).arg(js::numberString(double(std::llround(double(n) / 1024.0))));
    v.assembler->nalBytes.clear();
    QString line = QStringLiteral("video rx member %1: %2 fps, %3 frames, %4 key, %5 gaps, %6 dropped, %7 without codec; nal %8; sps %9")
                       .arg(uid)
                       .arg(js::toFixed1(v.frames * 1000.0 / (t - v.since)))
                       .arg(s.frames)
                       .arg(s.keys)
                       .arg(s.gaps)
                       .arg(s.dropped)
                       .arg(v.noCodec)
                       .arg(nal.isEmpty() ? QStringLiteral("-") : nal.join(QLatin1Char(' ')),
                            v.assembler->spsSize7.isEmpty() ? QStringLiteral("-") : v.assembler->spsSize7);
    line += QStringLiteral(", subset sps %1").arg(v.assembler->spsSize15.isEmpty() ? QStringLiteral("-") : v.assembler->spsSize15);
    if (m_media->hasVidAsked())
        line += QStringLiteral("; asked quality 0x%1").arg(QString::number(m_media->vidAsked(uid).value_or(0xff), 16));
    log(line);
    v.since = t;
    v.frames = 0;
}

void EngineCore::onVideoPacket(const VideoPacket& pkt) {
    const CallPtr c = m_call;
    if (!c || c->state != QLatin1String("connected") || !m_ui->rich()) return;
    if (c->group) {
        if (double(pkt.ssrc) == c->localUid || (c->shareScreenId != 0 && double(pkt.ssrc) == c->shareScreenId)) return;
        auto it = c->videos.find(pkt.ssrc);
        if (it == c->videos.end()) {
            if (c->videos.size() >= kMaxMemberVideos) return;
            const uint32_t ssrc = pkt.ssrc;
            MemberVideo& v = c->videos[ssrc];
            MemberVideo* vp = &v;
            std::weak_ptr<Call> weak = c;
            v.assembler = std::make_unique<VideoAssembler>(
                [this, vp, ssrc, weak](const VideoFrame& f) {
                    if (!weak.lock()) return;
                    if (f.key) {
                        const QString codec = avcCodecString(f.data);
                        if (!codec.isEmpty()) vp->codec = codec;
                    }
                    if (vp->codec.isEmpty()) {
                        ++vp->noCodec;
                        return;
                    }
                    noteMemberRx(*vp, ssrc);
                    m_ui->video(UiVideo{f.key, vp->codec, f.data, ssrc});
                },
                [this] { return now(); }, true, [this, ssrc] { askPeerKey(QStringLiteral("gap"), QJsonValue(double(ssrc))); });
            it = c->videos.find(ssrc);
        }
        it->second.assembler->push(pkt);
        return;
    }
    if (!c->video) {
        Call* cp = c.get();
        c->video = std::make_unique<VideoAssembler>(
            [this, cp](const VideoFrame& f) {
                if (f.key) {
                    const QString codec = avcCodecString(f.data);
                    if (!codec.isEmpty()) cp->videoCodec = codec;
                }
                noteVideoRx(*cp);
                m_ui->video(UiVideo{f.key, cp->videoCodec.isEmpty() ? QStringLiteral("avc1.64001e") : cp->videoCodec, f.data, std::nullopt});
            },
            [this] { return now(); }, false, [this] { askPeerKey(QStringLiteral("gap")); });
    }
    c->video->push(pkt);
}

void EngineCore::connectCaller(const QString& rtpSerIp) {
    const CallPtr c = m_call;
    if (!c || c->role != QLatin1String("caller") || c->state == QLatin1String("connected") || c->state == QLatin1String("ended")) return;
    if (c->ringTimer) {
        c->ringTimer->stop();
        c->ringTimer->deleteLater();
        c->ringTimer = nullptr;
    }
    c->state = QStringLiteral("connected");
    c->startedAt = wallNow();
    c->startedMono = now();
    m_media->start(c->role, rtpSerIp);
    send(QStringLiteral("sendSignal"), 408, {{"callId", c->callId}, {"calleeId", c->peerId}});
    if (c->muted) micState(false);
    if (isNum(c->type, 3)) {
        camMic();
        std::weak_ptr<Call> weak = c;
        later(2000, [this, weak] {
            const CallPtr c = weak.lock();
            if (c && m_call == c && c->state == QLatin1String("connected")) camMic();
        });
    }
    m_ui->status(QStringLiteral("connected"), c->startedAt);
}

void EngineCore::earlyAudio(const QString& phase) {
    const CallPtr c = m_call;
    if (!c || c->group || c->role != QLatin1String("caller") || c->state == QLatin1String("connected") || c->state == QLatin1String("ended")) return;
    if (phase == QLatin1String("first") && c->state == QLatin1String("calling")) {
        c->state = QStringLiteral("ringing");
        m_ui->status(QStringLiteral("ringing"));
        log(QStringLiteral("peer audio during setup, no ring signal yet"));
        setCallTimeout(c, kRingTimeoutMs);
        return;
    }
    if (phase == QLatin1String("stream")) {
        log(QStringLiteral("answer signal missing, connecting on peer audio"));
        connectCaller(QString());
    }
}

void EngineCore::audioFault(const QString& kind) {
    const CallPtr c = m_call;
    if (!c || c->state == QLatin1String("ended")) return;
    if (kind == QLatin1String("audio")) {
        c->audioFaults.insert(QStringLiteral("mic"));
        c->audioFaults.insert(QStringLiteral("speaker"));
    } else {
        c->audioFaults.insert(kind);
    }
    const bool mic = c->audioFaults.contains(QStringLiteral("mic"));
    const bool speaker = c->audioFaults.contains(QStringLiteral("speaker"));
    const QString code = mic && speaker ? QStringLiteral("audioMicSpeakerFailed")
                         : mic          ? QStringLiteral("audioMicFailed")
                                        : QStringLiteral("audioSpeakerFailed");
    if (code == c->audioNotice) return;
    c->audioNotice = code;
    QStringList faults;
    for (const QString& k : {QStringLiteral("mic"), QStringLiteral("speaker")})
        if (c->audioFaults.contains(k)) faults << k;
    log(QStringLiteral("audio fault: %1").arg(faults.join(QLatin1Char(' '))));
    if (m_ui->rich()) m_ui->notice(code);
}

void EngineCore::audioRecovered(const QString& kind) {
    const CallPtr c = m_call;
    if (!c || c->state == QLatin1String("ended")) return;
    if (!c->audioFaults.contains(kind)) return;
    c->audioFaults.remove(kind);
    log(QStringLiteral("audio recovered: %1").arg(kind));
    if (c->audioFaults.isEmpty()) {
        c->audioNotice.clear();
        if (m_ui->rich()) m_ui->clearNotice();
        return;
    }
    audioFault(c->audioFaults.contains(QStringLiteral("mic")) ? QStringLiteral("mic") : QStringLiteral("speaker"));
}

void EngineCore::mediaAudioRecovered(const QString& kind) { audioRecovered(kind); }

void EngineCore::onPeerSignal(signalling::PeerAct kind, const CallPtr& c) {
    if (c->group || c->state != QLatin1String("connected")) return;
    switch (kind) {
    case signalling::PeerAct::HoldRequest:
    case signalling::PeerAct::UnholdRequest: {
        const bool held = kind == signalling::PeerAct::HoldRequest;
        c->peerHeld = held;
        log(QStringLiteral("peer %1 the call").arg(held ? QStringLiteral("put on hold") : QStringLiteral("resumed")));
        m_ui->extra(QStringLiteral("peerHeld"), held);
        send(QStringLiteral("sendSignal"), held ? 412 : 414,
             {{"toId", c->peerId}, {"callId", c->callId}, {"status", 0}});
        return;
    }
    case signalling::PeerAct::VideoRequest:
        if (hasVideo(*c) || c->upgradeAsked) return;
        c->upgradeAsked = true;
        log(QStringLiteral("peer asks to switch the call to video"));
        m_ui->extra(QStringLiteral("upgradeRequest"), true);
        return;
    case signalling::PeerAct::VideoAccepted:
        c->videoUpgraded = true;
        c->upgradePending = false;
        log(QStringLiteral("peer accepted the video upgrade"));
        m_ui->extra(QStringLiteral("video"), true);
        return;
    case signalling::PeerAct::Unknown:
        return;
    }
}

void EngineCore::peerEnded(const QString& why) {
    const CallPtr c = m_call;
    if (!c || c->state == QLatin1String("ended")) return;
    log(QStringLiteral("peer ended: %1").arg(why));
    if (c->state == QLatin1String("connected")) {
        send(QStringLiteral("request"), QStringLiteral("showNotification"),
             {{"isGroup", false}, {"reason", "partner_endcall"}, {"toUid", c->peerId}, {"userId", c->peerId}});
    }
    finish(c->state == QLatin1String("connected") ? 50 : 103);
}

void EngineCore::onRecvSignal(const QString& command, const QJsonObject& data) {
    const CallPtr c = m_call;
    if (command == QLatin1String("401")) {
        if (!c || c->state != QLatin1String("calling")) return;
        const QJsonValue replyId = data.value("id");
        if (!replyId.isUndefined() && !replyId.isNull() && num(replyId) != c->callId) return;
        const QJsonValue servers = data.value("servers");
        if (js::truthy(data.value("status")) || !servers.isArray() || servers.toArray().isEmpty()) {
            log(QStringLiteral("recvSignal 401 without servers %1 %2").arg(str(data.value("status")), str(data.value("msg"))));
            m_ui->status(QStringLiteral("callFailed"));
            finish(103);
            return;
        }
        c->sessId = data.value("sessId");
        c->localUid = jsOr0(num(data.value("fromId")));
        if (c->localUid == 0) c->localUid = jsOr0(num(m_local.value("id")));
        const QJsonValue zc = data.value("zrtc_config");
        NegotiatedParams p;
        p.muted = c->muted;
        p.speakerOff = c->speakerOff;
        p.servers = servers.toArray();
        p.config = js::truthy(zc) ? zc.toObject() : QJsonObject();
        p.srtpMode = js::truthy(zc) ? zc.toObject().value("srtpMode") : QJsonValue();
        p.sessId = js::truthy(c->sessId) ? str(c->sessId) : QString();
        p.callId = c->callId;
        p.role = c->role;
        p.localUid = c->localUid;
        p.peerUid = jsOr0(num(data.value("toId")));
        m_media->onNegotiated(p);
        m_ui->setPlainMedia(plainGroupMedia(p));
        std::weak_ptr<Call> weak = c;
        const QJsonObject first = servers.toArray().at(0).toObject();
        m_media->prepare(c->role, [this, weak, first](std::optional<InitReply> best) {
            const CallPtr c = weak.lock();
            if (!c || m_call != c || c->state == QLatin1String("ended")) return;
            const QJsonObject chosen = best ? best->server.raw : first;
            if (!best && m_media->sendUdp()) {
                m_ui->status(QStringLiteral("serverUnreachable"));
                hangup(QStringLiteral("no-server"));
                return;
            }
            send416(c, chosen, best ? best->publicAddr : std::nullopt);
        });
        return;
    }
    if (command == QLatin1String("12433")) {
        if (c && c->group && c->role == QLatin1String("caller") && c->state == QLatin1String("calling")) groupRequestAnswered(data);
        return;
    }
    if (command == QLatin1String("12434") || command == QLatin1String("12437")) {
        if (c && c->group) {
            const QJsonValue src = js::truthy(data.value("params")) ? data.value("params") : data.value("data");
            const QJsonObject body = js::parseMaybeJson(src);
            log(QStringLiteral("recvSignal %1 %2").arg(command, QString::fromUtf8(jsonStringify(body)).left(300)));
            if (command == QLatin1String("12434") && c->role == QLatin1String("caller")) groupRinging(uidsOf(body.value("toId")));
        }
        return;
    }
    if (command == QLatin1String("12435")) {
        groupInviteAnswered(data);
        return;
    }
    if (command == QLatin1String("411") || command == QLatin1String("413")) {
        onHoldReply(command == QLatin1String("411"), data);
        return;
    }
    if (command == QLatin1String("12056")) {
        onVideoUpgradeReply(data);
        return;
    }
    if (command == QLatin1String("12043")) {
        groupJoinResponse(data);
        return;
    }
    if (command == QLatin1String("12097")) {
        if (!c || !c->group || c->state != QLatin1String("connected")) return;
        const QJsonObject r = js::parseMaybeJson(data.value("data"));
        if (num(r.value("error")) == 0) groupPresence(r.value("partnerInfo").toArray());
        if (num(r.value("error")) == -3 && c->role == QLatin1String("caller") && !c->answered) return;
        if (r.contains("error") && num(r.value("error")) != 0) {
            const double lastRx = m_media->lastRxAt();
            const double idle = lastRx != 0 ? now() - lastRx : INFINITY;
            const QString msg = strOr(r.value("message"));
            if (idle < kGroupMediaIdleMs) {
                log(QStringLiteral("group ping fail: %1 %2 (media still flowing; staying)").arg(str(r.value("error")), msg));
                return;
            }
            log(QStringLiteral("group ping fail: %1 %2").arg(str(r.value("error")), msg));
            groupFinish(50, QStringLiteral("groupEnded"), true);
        }
        return;
    }
    if (command == QLatin1String("409") || command == QLatin1String("405")) {
        if (js::truthy(data.value("callId")) && c && str(data.value("callId")) != fmtNum(c->callId)) return;
        if (c && c->state != QLatin1String("ended")) {
            if (c->state == QLatin1String("incoming")) finish(0, QString(), false);
            else peerEnded(QStringLiteral("recvSignal %1").arg(command));
        }
        return;
    }
    static const QStringList acks{"402", "407", "416", "408", "406", "12006", "12064", "12065"};
    if (acks.contains(command)) return;
    if (command == QLatin1String("12044")) {
        if (!c || !c->group) return;
        QJsonObject r = js::parseMaybeJson(js::truthy(data.value("data")) ? data.value("data") : data.value("params"));
        if (r.value("params").isString()) r = js::parseMaybeJson(r.value("params"));
        const double id = num(r.value("shareScreenId"));
        log(QStringLiteral("group share response %1").arg(QString::fromUtf8(jsonStringify(r)).left(300)));
        if (!(id > 0)) return;
        const double prev = c->shareScreenId;
        c->shareScreenId = id;
        c->removeMember(MemberKey::ofUid(id));
        c->videos.erase(js::toUint32(id));
        groupStatus();
        if (c->sharing && prev != id) screenShare(true);
        return;
    }
    log(QStringLiteral("recvSignal %1").arg(command));
}

QJsonObject EngineCore::extendData(const Call& c, const QJsonObject& server, const std::optional<QByteArray>& publicAddr,
                                   const QJsonObject& extra) const {
    QJsonArray p2p;
    if (publicAddr && publicAddr->contains('|')) {
        const QList<QByteArray> parts = publicAddr->split('|');
        p2p.append(QJsonObject{{"ip", QString::fromLatin1(parts.value(0))},
                               {"port", js::number(QJsonValue(QString::fromLatin1(parts.value(1))))},
                               {"type", 1}});
    }
    QJsonObject sa;
    sa.insert("rtcp", server.value("rtcpaddr"));
    sa.insert("rtcpIPv6", server.value("rtcpIPv6"));
    sa.insert("rtp", server.value("rtpaddr"));
    sa.insert("rtpIPv6", server.value("rtpIPv6"));
    sa.insert("tpType", 0);
    QJsonObject o{{"callType", isNum(c.type, 3) ? 1 : 0},
                  {"fecTP", 0},
                  {"gccAudio", 1},
                  {"gccEarlyCall", 0},
                  {"gccMode", 1},
                  {"gccSVLR", 1},
                  {"maxFT", 60},
                  {"newZrtc", 1},
                  {"p2p", p2p},
                  {"packetMode", 2},
                  {"platform", 2},
                  {"sP2P", 0},
                  {"serverAddr", QJsonArray{sa}},
                  {"spTcp", 1},
                  {"srtcp", 0},
                  {"srtpMode", 1},
                  {"supportCallBusy", 1},
                  {"supportHevcDecode", 0},
                  {"tpType", 0},
                  {"video", QJsonObject{{"codec", QJsonArray{QJsonObject{{"name", "h264"}, {"payload", 97}}}}}}};
    for (auto it = extra.begin(); it != extra.end(); ++it) o.insert(it.key(), it.value());
    return o;
}

void EngineCore::send416(const CallPtr& c, const QJsonObject& server, const std::optional<QByteArray>& publicAddr) {
    QJsonObject data{{"callId", c->callId},
                     {"calleeId", c->peerId},
                     {"codec", kCodec},
                     {"extendData", jsonCpp(extendData(*c, server, publicAddr))},
                     {"session", c->sessId}};
    data.insert("rtcpAddress", server.value("rtcpaddr"));
    data.insert("rtpAddress", server.value("rtpaddr"));
    send(QStringLiteral("sendSignal"), 416, data);
}

void EngineCore::hangup(const QString& why) {
    const CallPtr c = m_call;
    if (!c || c->state == QLatin1String("ended")) {
        send(QStringLiteral("update"), QStringLiteral("callState"), {{"state", "free"}});
        m_ui->close(QStringLiteral("ended"));
        return;
    }
    log(QStringLiteral("hangup: %1").arg(why));
    if (c->group) {
        groupHangup(why);
        return;
    }
    if (c->state == QLatin1String("incoming")) {
        reject(why);
        return;
    }
    if (c->state == QLatin1String("connected")) {
        send(QStringLiteral("sendSignal"), 409, {{"callId", c->callId}, {"toId", c->peerId}});
    } else {
        send(QStringLiteral("sendSignal"), 405,
             {{"callId", c->callId}, {"callType", isNum(c->type, 3) ? 1 : 0}, {"status", 0}, {"toId", c->peerId}});
    }
    finish(c->state == QLatin1String("connected") ? 50 : 103,
           why == QLatin1String("no-server") ? QStringLiteral("serverUnreachable") : QString());
}

void EngineCore::clearCallTimers(Call& c) {
    for (QPointer<QTimer>* t : {&c.ringTimer, &c.pingTimer}) {
        if (*t) {
            (*t)->stop();
            (*t)->deleteLater();
            *t = nullptr;
        }
    }
}

void EngineCore::finish(int status, const QString& closeCode, bool emitSignals) {
    const CallPtr c = m_call;
    if (!c || c->state == QLatin1String("ended")) return;
    rememberEndedCall(QJsonValue(c->callId));
    const bool connected = c->state == QLatin1String("connected");
    c->state = QStringLiteral("ended");
    clearCallTimers(*c);
    const MediaStats stats = js::truthy(c->sessId) ? m_media->stats().value_or(MediaStats{}) : MediaStats{};
    m_media->stop();
    const double duration = connected ? double(std::llround((now() - c->startedMono) / 1000.0)) : 0;
    const bool role = c->role == QLatin1String("caller");
    if (emitSignals) {
        send(QStringLiteral("update"), QStringLiteral("bubble"), {{"duration", duration}, {"partnerId", c->peerId}, {"role", role}});
        const QJsonObject stat{{"Codec", QJsonArray{"opus/16000/1", "20"}},
                               {"NewZRTC", 1},
                               {"RxTotalPkt", stats.rx},
                               {"SrtpMode", 1},
                               {"TxTotalPkt", stats.tx},
                               {"sysInfo", "native-engine"}};
        send(QStringLiteral("sendSignal"), 406,
             {{"callId", c->callId},
              {"data", QString::fromUtf8(jsonStringify(stat))},
              {"duration", duration},
              {"partnerId", c->peerId},
              {"role", role},
              {"status", status}});
    }
    send(QStringLiteral("update"), QStringLiteral("callState"), {{"state", "free"}});
    if (!closeCode.isEmpty()) m_ui->close(closeCode);
    else if (connected) m_ui->close(QStringLiteral("endedWithDuration"), QJsonObject{{"duration", duration}});
    else m_ui->close(QStringLiteral("ended"));
    m_call.reset();
}

void EngineCore::mediaTimeout() { hangup(QStringLiteral("media-timeout")); }
void EngineCore::mediaFailed(const QString& why) { hangup(QStringLiteral("media-%1").arg(why)); }
void EngineCore::mediaPeerEnd(const QString& why, double callId) {
    const CallPtr c = m_call;
    if (!c || !signalling::peerEndApplies(c->callId, callId)) {
        log(QStringLiteral("stale peer end ignored: %1").arg(why));
        return;
    }
    if (c->group) groupEnded(why.isEmpty() ? QStringLiteral("server") : why);
    else peerEnded(QStringLiteral("server"));
}
void EngineCore::mediaEarlyAudio(const QString& phase) { earlyAudio(phase); }
void EngineCore::mediaAudioFault(const QString& kind) { audioFault(kind); }
void EngineCore::mediaMicVolume(int pct) {
    if (m_ui->rich()) m_ui->micVolume(pct);
}
void EngineCore::mediaMicAutoGain(bool on) {
    if (m_ui->rich()) m_ui->micAutoGain(on);
}
void EngineCore::mediaNoiseSuppressionAvailable(bool available) {
    if (m_ui->rich()) m_ui->noiseSuppressionAvailable(available);
}
void EngineCore::mediaMicLevel(int level) {
    if (m_ui->rich()) m_ui->micLevel(level);
}
void EngineCore::mediaRoster(const QVector<uint32_t>& uids) { groupRoster(uids); }
void EngineCore::mediaMemberLeft(uint32_t uid) { groupMemberLeft(double(uid), QStringLiteral("server")); }
void EngineCore::mediaMemberAudio(uint32_t uid) { groupMemberIn(double(uid)); }
void EngineCore::mediaMemberSpeaking(uint32_t uid, bool on) {
    if (m_call && m_call->group && m_ui->rich()) m_ui->speaking(uid, on);
}
void EngineCore::mediaVideo(const VideoPacket& pkt) { onVideoPacket(pkt); }
void EngineCore::mediaKeyframe(const QString& why) { requestKeyFrame(why); }
void EngineCore::mediaSendProfile(const SendProfile& p) {
    if (m_call && m_ui->rich()) m_ui->setCameraEncode(p.toJson());
}

void EngineCore::mediaNetwork(const NetworkState& n) {
    if (m_call && m_ui->rich()) m_ui->setNetwork(n.toJson());
}

void EngineCore::uiHangup() { hangup(QStringLiteral("local")); }
void EngineCore::uiRecord(bool on) {
    m_media->setRecording(on);
}
void EngineCore::uiMute(bool on) {
    const CallPtr c = m_call;
    if (!c) {
        m_media->setMute(on);
        return;
    }
    c->muted = on;
    applyMicMute(*c);
    if (c->group) {
        log(QStringLiteral("group mute %1").arg(on ? QStringLiteral("on") : QStringLiteral("off")));
        groupBroadcast();
    }
}

void EngineCore::applyMicMute(const Call& c) {
    const bool silent = c.muted || c.held;
    m_media->setMute(silent);
    if (!c.group) micState(!silent);
}

void EngineCore::uiHold(bool on) {
    const CallPtr c = m_call;
    if (!c || c->group || c->state != QLatin1String("connected") || c->held == on || c->holdPending) return;
    c->holdPending = true;
    c->holdTarget = on;
    send(QStringLiteral("sendSignal"), on ? 411 : 413, signalling::holdPayload(c->peerId, c->callId));
}

void EngineCore::onHoldReply(bool wanted, const QJsonObject& data) {
    const CallPtr c = m_call;
    if (!c || c->group || !c->holdPending || c->holdTarget != wanted) return;
    c->holdPending = false;
    if (data.value(QStringLiteral("failed")).toBool()) {
        log(QStringLiteral("hold request failed"));
        m_ui->notice(wanted ? QStringLiteral("holdFailed") : QStringLiteral("resumeFailed"));
        return;
    }
    c->held = wanted;
    applyMicMute(*c);
    m_ui->extra(QStringLiteral("held"), wanted);
}

void EngineCore::sendVideoUpgrade(const Call& c, int status) {
    send(QStringLiteral("sendSignal"), 12056, signalling::peerCallPayload(c.callId, c.peerId, status));
}

void EngineCore::uiVideoUpgradeRequest() {
    const CallPtr c = m_call;
    if (!c || c->group || c->state != QLatin1String("connected") || hasVideo(*c) || c->upgradeAsked || c->upgradePending) return;
    c->upgradePending = true;
    sendVideoUpgrade(*c, 1);
}

void EngineCore::uiVideoUpgradeResponse(bool accept) {
    const CallPtr c = m_call;
    if (!c || c->group || !c->upgradeAsked) return;
    c->upgradeAsked = false;
    m_ui->extra(QStringLiteral("upgradeRequest"), false);
    if (!accept) {
        sendVideoUpgrade(*c, 0);
        return;
    }
    c->upgradePending = true;
    sendVideoUpgrade(*c, 1);
}

void EngineCore::onVideoUpgradeReply(const QJsonObject& data) {
    const CallPtr c = m_call;
    if (!c || c->group || !c->upgradePending) return;
    c->upgradePending = false;
    if (data.value(QStringLiteral("failed")).toBool()) {
        log(QStringLiteral("video upgrade failed"));
        m_ui->notice(QStringLiteral("videoUpgradeFailed"));
        return;
    }
    c->videoUpgraded = true;
    m_ui->extra(QStringLiteral("video"), true);
}

void EngineCore::uiSpeaker(bool on) {
    if (m_call) m_call->speakerOff = on;
    m_media->setSpeaker(on);
}
void EngineCore::uiVideoFrame(const OutVideoFrame& f) {
    if (m_call && m_call->state == QLatin1String("connected")) m_media->sendVideoFrame(f);
}
void EngineCore::uiCamera(bool on) { camMic(on); }
void EngineCore::uiDevice(const QString& kind, const QString& name) { m_media->setDevice(kind, name); }
void EngineCore::uiMicVolume(double pct) { m_media->setMicVolume(pct); }
void EngineCore::uiMicAutoGain(bool on) { m_media->setMicAutoGain(on); }
void EngineCore::uiNoiseSuppression(bool on) { m_media->setNoiseSuppression(on); }
void EngineCore::uiScreen(bool on) { screenShare(on); }
void EngineCore::uiNeedKey(const QString& why, const QJsonValue& src) { askPeerKey(QStringLiteral("window ") + why, src); }
void EngineCore::uiTile(uint32_t src, double width) {
    if (m_call) m_media->setMemberRenderWidth(src, width);
}

}

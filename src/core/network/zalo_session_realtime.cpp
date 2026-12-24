#include "timeouts.h"
#include "zalo_session.h"
#include "core/platform/app_settings.h"
#include "error_catalog.h"
#include "json_view.h"
#include "log_redaction.h"
#include "proxy_resolver.h"
#include "realtime_socket.h"
#include "zalo_crypto.h"

#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRandomGenerator>
#include <QThreadPool>
#include <QtEndian>

namespace Zalos::Core::Network {

namespace {
constexpr int kWsReconnectFirstMs = 5000;
constexpr int kWsReconnectMaxMs = 30000;
constexpr int kWsAuthCooldownFirstMs = 30000;
constexpr int kWsAuthCooldownMaxMs = 300000;
constexpr int kWsReconnectMaxShift = 3;
constexpr int kWsAuthCooldownMaxShift = 4;
}

bool ZaloSession::isWsAuthRefusalCode(int code) {
    return code == 600 || code == -102;
}

int ZaloSession::wsFrameErrorCode(const QJsonObject& frame) {
    const QJsonValue raw = frame.value(QStringLiteral("error_code"));
    if (raw.isDouble()) return int(raw.toInteger());
    if (raw.isString()) {
        bool ok = false;
        const int code = raw.toString().trimmed().toInt(&ok);
        return ok ? code : 0;
    }
    return 0;
}

int ZaloSession::wsReconnectBaseMs(int attempt) {
    const int shift = qBound(0, attempt, kWsReconnectMaxShift);
    return qMin(kWsReconnectMaxMs, kWsReconnectFirstMs * (1 << shift));
}

int ZaloSession::wsReconnectDelayMs(int attempt, int jitterMs) {
    const int half = wsReconnectBaseMs(attempt) / 2;
    return half + qBound(0, jitterMs, half);
}

int ZaloSession::wsAuthCooldownMs(int refusals) {
    const int shift = qBound(0, refusals - 1, kWsAuthCooldownMaxShift);
    return qMin(kWsAuthCooldownMaxMs, kWsAuthCooldownFirstMs * (1 << shift));
}

void ZaloSession::scheduleWsReconnect() {
    if (m_secretKey.isEmpty() || m_wsReconnectTimer.isActive()) return;
    if (m_wsAuthedAt.isValid() && m_wsAuthedAt.elapsed() >= Timeouts::kWsHealthyResetMs) m_wsReconnectAttempts = 0;
    m_wsAuthedAt.invalidate();
    const int attempt = m_wsReconnectAttempts++;
    const int jitterMs = int(QRandomGenerator::global()->bounded(quint32(wsReconnectBaseMs(attempt) / 2) + 1U));
    m_wsReconnectTimer.start(wsReconnectDelayMs(attempt, jitterMs));
}

void ZaloSession::onWsAuthRefused(int code) {
    const int refusals = ++m_wsAuthRefusals;
    disconnectRealtime();
    m_wsReconnectTimer.start(wsAuthCooldownMs(refusals));
    if (refusals == 1) emit realtimeAuthRefused(code);
}

void ZaloSession::probeRealtime(int pongTimeoutMs) {
    if (m_secretKey.isEmpty() || m_replacedByOtherClient) return;
    if (m_wsAuthRefusals > 0 && m_wsReconnectTimer.isActive()) return;
    m_wsReconnectAttempts = 0;
    m_wsReconnectTimer.stop();
    if (!m_ws) {
        connectRealtime();
        return;
    }
    if (!m_realtimeReady) {
        disconnectRealtime();
    m_pendingWsFrames.clear();
        connectRealtime();
        return;
    }
    sendWs(2, 1, QJsonObject{{"eventId", QDateTime::currentMSecsSinceEpoch()}}, QString());
    m_pongWatchdog.start(pongTimeoutMs);
}

void ZaloSession::connectRealtime() {
    m_wsReconnectTimer.stop();
    m_replacedByOtherClient = false;
    const QJsonArray urls = m_loginInfo.value("zpw_ws").toArray();
    if (urls.isEmpty() || m_ws) return;

    resetWsInbox();
    m_ws = new RealtimeSocket(QStringLiteral("https://chat.zalo.me"), this);
    connect(m_ws, &RealtimeSocket::binaryMessageReceived, this, &ZaloSession::onWsBinary);
    connect(m_ws, &RealtimeSocket::textMessageReceived, this, [this](const QString&) { m_pongWatchdog.stop(); });
    connect(m_ws, &RealtimeSocket::pong, this, [this](quint64, const QByteArray&) { m_pongWatchdog.stop(); });
    RealtimeSocket* socket = m_ws;
    connect(m_ws, &RealtimeSocket::errorOccurred, this, [socket](QAbstractSocket::SocketError err) {
        qWarning() << "[ZaloSession] realtime socket error" << int(err) << socket->errorString();
    });
    connect(m_ws, &RealtimeSocket::disconnected, this, [this]() {
        const bool wasReady = m_realtimeReady;
        const quint16 closeCode = m_ws ? m_ws->closeCode() : WsClose::Normal;
        qWarning() << "[ZaloSession] realtime closed code" << int(closeCode) << "ready" << wasReady
                   << "replaced" << m_replacedByOtherClient << "reason" << (m_ws ? m_ws->closeReason() : QString());
        m_pingTimer.stop();
        m_pongWatchdog.stop();
        m_realtimeReady = false;
        m_cipherKey.clear();
        m_serverQueues.clear();
        m_pullPages.clear();
        m_catchUpCmds.clear();
        m_pullRequested.clear();
        if (m_ws) {
            m_ws->deleteLater();
            m_ws = nullptr;
        }
        if (wasReady) emit realtimeStateChanged(false);
        if (m_replacedByOtherClient || closeCode == 3000 || m_secretKey.isEmpty()) return;
        const QJsonArray all = m_loginInfo.value("zpw_ws").toArray();
        m_wsUrlIndex = all.isEmpty() ? 0 : (m_wsUrlIndex + 1) % all.size();
        scheduleWsReconnect();
    });

    const QString base = urls.at(qMin(m_wsUrlIndex, int(urls.size()) - 1)).toString();
    QUrl wsUrl = makeUrl(base, {{"t", QString::number(QDateTime::currentMSecsSinceEpoch())}});
    if (wsUrl.path().isEmpty()) wsUrl.setPath(QStringLiteral("/"));
    QNetworkRequest req(wsUrl);
    req.setHeader(QNetworkRequest::UserAgentHeader, m_userAgent.isEmpty() ? defaultUserAgent() : m_userAgent);
    req.setRawHeader("Accept-Language", "vi-VN,vi;q=0.9,en-US;q=0.8,en;q=0.7");
    req.setRawHeader("Cache-Control", "no-cache");
    QStringList cookieParts;
    bool hasUin = false;
    bool hasSek = false;
    for (const QNetworkCookie& c : m_jar->cookiesForUrl(QUrl("https://chat.zalo.me/"))) {
        const QByteArray name = c.name();
        const bool authCookie = name == "zpw_uin" || name == "zpw_sek";
        if (authCookie && c.value().isEmpty()) continue;
        if (name == "zpw_uin") hasUin = true;
        if (name == "zpw_sek") hasSek = true;
        cookieParts << QString::fromUtf8(name) + "=" + QString::fromUtf8(c.value());
    }
    if (!hasUin && !m_uid.isEmpty()) {
        cookieParts << QStringLiteral("zpw_uin=") + m_uid;
    }
    const QString sek = m_loginInfo.value(QStringLiteral("zpw_sek")).toString();
    if (!hasSek && !sek.isEmpty()) {
        cookieParts << QStringLiteral("zpw_sek=") + sek;
    }
    req.setRawHeader("Cookie", cookieParts.join("; ").toUtf8());
    QStringList queryKeys;
    for (const auto& item : QUrlQuery(req.url()).queryItems()) queryKeys << item.first;
    int headerBytes = 0;
    for (const QByteArray& name : req.rawHeaderList()) headerBytes += int(name.size() + req.rawHeader(name).size()) + 4;
    m_wsAttempt = QStringLiteral("host=%1 path=%2 query=%3 cookies=%4 headerBytes=%5 client=zalos")
                      .arg(req.url().host(), req.url().path(), queryKeys.join(','))
                      .arg(cookieParts.size())
                      .arg(headerBytes);
    m_ws->setProxy(ProxyResolver::forUrl(wsUrl));
    m_ws->open(req);
    m_pongWatchdog.start(20000);
}

void ZaloSession::disconnectRealtime() {
    flushQueueCursors();
    m_wsReconnectTimer.stop();
    m_pingTimer.stop();
    m_pongWatchdog.stop();
    m_realtimeReady = false;
    m_cipherKey.clear();
    m_pendingWsFrames.clear();
    resetWsInbox();
    if (m_ws) {
        RealtimeSocket* ws = m_ws;
        m_ws = nullptr;
        ws->disconnect(this);
        ws->close();
        ws->deleteLater();
    }
}


namespace {
bool isHistoryQueue(int cmd, int subCmd) {
    return subCmd == 1 && (cmd == 510 || cmd == 511 || cmd == 610 || cmd == 611);
}
constexpr int kMaxPullPages = 150;

bool parsePullMoreFlag(const QJsonValue& v) {
    if (v.isBool()) return v.toBool();
    if (v.isDouble()) return v.toInteger() == 1;
    if (v.isString()) {
        const QString s = v.toString().trimmed();
        return s == QLatin1String("1") || s.compare(QLatin1String("true"), Qt::CaseInsensitive) == 0;
    }
    return false;
}

QJsonValue lastMessageIdOf(const QJsonObject& data) {
    for (const char* key : {"msgs", "groupMsgs"}) {
        const QJsonArray items = data.value(key).toArray();
        if (items.isEmpty()) continue;
        const QString id = items.last().toObject().value("msgId").toVariant().toString().trimmed();
        if (!id.isEmpty() && id != QLatin1String("0")) return QJsonValue(id);
    }
    return QJsonValue();
}

bool parseCursorUint64(const QJsonValue& v, quint64* out) {
    if (v.isDouble()) {
        const qint64 n = v.toInteger(-1);
        if (n <= 1) return false;
        if (out) *out = static_cast<quint64>(n);
        return true;
    }
    if (v.isString()) {
        const QString s = v.toString().trimmed();
        if (s.isEmpty() || s == QLatin1String("0") || s == QLatin1String("1")) return false;
        bool ok = false;
        const quint64 n = s.toULongLong(&ok);
        if (!ok || n <= 1) return false;
        if (out) *out = n;
        return true;
    }
    return false;
}

bool isValidQueueCursor(const QJsonValue& v) {
    if (v.isDouble()) return v.toInteger(0) > 1;
    if (v.isString()) {
        const QString s = v.toString().trimmed();
        return !s.isEmpty() && s != QLatin1String("0") && s != QLatin1String("1");
    }
    return false;
}
}

QJsonValue ZaloSession::extractQueueCursor(const QJsonObject& data, int cmd, int subCmd) {
    const QJsonValue direct = data.value("lastActionId");
    if (isValidQueueCursor(direct)) return direct;

    const QJsonValue statusLast = data.value("queueStatus").toObject()
                                      .value(QStringLiteral("%1_%2").arg(cmd).arg(subCmd)).toObject()
                                      .value("lastId");
    if (isValidQueueCursor(statusLast)) return statusLast;

    const QJsonArray controls = data.value("controls").toArray();
    quint64 bestNum = 0;
    QString bestText;
    for (const QJsonValue& item : controls) {
        const QJsonValue raw = item.toObject().value("actionId");
        quint64 num = 0;
        if (!parseCursorUint64(raw, &num)) continue;
        if (num > bestNum) {
            bestNum = num;
            bestText = raw.isString() ? raw.toString().trimmed() : QString::number(num);
        }
    }
    return bestNum > 1 ? QJsonValue(bestText) : QJsonValue();
}

QJsonObject ZaloSession::initialPullPayload(const QJsonValue& cursor) {
    if (!cursor.isUndefined() && !cursor.isNull()) {
        return {{"first", false}, {"lastId", cursor}, {"preIds", QJsonArray()}};
    }
    return {{"first", true}, {"lastId", 1}, {"preIds", QJsonArray()}};
}

QList<QPair<int, int>> ZaloSession::queuesFromAuth(const QJsonObject& auth) {
    QList<QPair<int, int>> out;
    const QJsonObject data = auth.value("data").toObject();
    for (const char* key : {"ctrl_qCmds", "qCmds"}) {
        for (const QJsonValue& v : data.value(key).toArray()) {
            const QJsonObject q = v.toObject();
            if (!q.contains("cmd")) continue;
            const QPair<int, int> pair(q.value("cmd").toInt(), q.value("subCmd").toInt(0));
            if (pair.first > 0 && !out.contains(pair)) out.append(pair);
        }
    }
    return out;
}

QJsonObject ZaloSession::nextPullPage(const QJsonObject& data, int cmd, int subCmd, const QJsonValue& requested) {
    if (!parsePullMoreFlag(data.value("more"))) return {};
    const QJsonObject status = data.value("queueStatus").toObject()
                                   .value(QStringLiteral("%1_%2").arg(cmd).arg(subCmd)).toObject();
    QJsonValue lastId = data.value("lastActionId");
    if (lastId.isUndefined() || lastId.isNull()) lastId = status.value("lastId");
    if (lastId.isUndefined() || lastId.isNull()) lastId = lastMessageIdOf(data);
    if (lastId.isUndefined() || lastId.isNull()) return {};
    if (!requested.isUndefined() && !requested.isNull()
        && lastId.toVariant().toString() == requested.toVariant().toString()) {
        return {};
    }
    return {{"first", false}, {"lastId", lastId}, {"preIds", status.value("ids").toArray()}};
}

QPair<QString, QString> ZaloSession::seenTargetOf(const QJsonObject& seen, const QString& myUid) {
    QString msgId;
    for (const char* key : {"msgId", "realMsgId"}) {
        const QString id = seen.value(key).toVariant().toString();
        if (!id.isEmpty() && id != QLatin1String("0")) {
            msgId = id;
            break;
        }
    }
    QString thread;
    for (const char* key : {"idTo", "uidFrom"}) {
        const QString id = seen.value(key).toVariant().toString();
        if (!id.isEmpty() && id != QLatin1String("0") && id != myUid) {
            thread = id;
            break;
        }
    }
    return {thread, msgId};
}

void ZaloSession::restoreQueueCursors() {
    if (m_uid.isEmpty()) return;
    m_queueCursorsLoaded = true;
    const QJsonObject saved = QJsonDocument::fromJson(
        Platform::AppSettings::queueCursorsJson(m_uid).toUtf8()).object();
    for (auto it = saved.constBegin(); it != saved.constEnd(); ++it) {
        const QStringList parts = it.key().split(QLatin1Char('_'));
        if (parts.size() != 2) continue;
        bool cmdOk = false;
        bool subOk = false;
        const int cmd = parts.at(0).toInt(&cmdOk);
        const int subCmd = parts.at(1).toInt(&subOk);
        if (!cmdOk || !subOk || cmd <= 0 || isHistoryQueue(cmd, subCmd)) continue;
        if (!isValidQueueCursor(it.value())) continue;
        const int queueKey = (cmd << 8) | subCmd;
        if (!m_queueCursors.contains(queueKey)) m_queueCursors.insert(queueKey, it.value());
    }
}

void ZaloSession::saveQueueCursors() {
    if (m_uid.isEmpty()) return;
    QJsonObject out;
    for (auto it = m_queueCursors.constBegin(); it != m_queueCursors.constEnd(); ++it) {
        out.insert(QStringLiteral("%1_%2").arg(it.key() >> 8).arg(it.key() & 0xff), it.value());
    }
    Platform::AppSettings::setQueueCursorsJson(
        m_uid, QString::fromUtf8(QJsonDocument(out).toJson(QJsonDocument::Compact)));
}

void ZaloSession::flushQueueCursors() {
    if (!m_queueCursorSaveTimer.isActive()) return;
    m_queueCursorSaveTimer.stop();
    saveQueueCursors();
}

void ZaloSession::scheduleQueueCursorSave() {
    if (!m_queueCursorSaveTimer.isActive()) m_queueCursorSaveTimer.start();
}

void ZaloSession::forgetQueueCursors() {
    m_queueCursorSaveTimer.stop();
    m_queueCursors.clear();
    m_queueCursorsLoaded = false;
    Platform::AppSettings::clearQueueCursors(m_uid);
}

void ZaloSession::pullServerQueues() {
    if (!m_queueCursorsLoaded) restoreQueueCursors();
    for (const auto& q : std::as_const(m_serverQueues)) {
        if (isHistoryQueue(q.first, q.second)) continue;
        const int queueKey = (q.first << 8) | q.second;
        const QJsonValue cursor = m_queueCursors.value(queueKey);
        if (isValidQueueCursor(cursor)) m_catchUpCmds.insert(q.first);
        sendWs(q.first, q.second, initialPullPayload(cursor), QStringLiteral("reqId"));
    }
}

void ZaloSession::requestOldMessages(bool isGroup, const QString& lastMsgId) {
    m_pullPages.remove(((isGroup ? 511 : 510) << 8) | 1);
    m_pullRequested.remove(((isGroup ? 511 : 510) << 8) | 1);
    sendWs(isGroup ? 511 : 510, 1,
           {{"first", true}, {"lastId", lastMsgId.isEmpty() ? QJsonValue(QJsonValue::Null) : QJsonValue(lastMsgId)},
            {"preIds", QJsonArray()}});
}

void ZaloSession::requestOldReactions(bool isGroup) {
    const int cmd = isGroup ? 611 : 610;
    if (!canPullQueue(cmd, 1)) return;
    sendWs(cmd, 1, {{"first", true}, {"lastId", QJsonValue(QJsonValue::Null)}, {"preIds", QJsonArray()}});
}

bool ZaloSession::canPullQueue(int cmd, int subCmd) const {
    if (m_serverQueues.isEmpty()) return true;
    const QPair<int, int> pair(cmd, subCmd);
    return m_serverQueues.contains(pair);
}

void ZaloSession::enqueuePendingWsFrame(int cmd, int subCmd, QJsonObject data, const QString& reqIdKey) {
    if (cmd == 2 && subCmd == 1) return;
    constexpr int kMaxPendingOutbound = 32;
    while (m_pendingWsFrames.size() >= kMaxPendingOutbound) m_pendingWsFrames.removeFirst();
    m_pendingWsFrames.append(PendingWsFrame{cmd, subCmd, std::move(data), reqIdKey});
}

void ZaloSession::sendWs(int cmd, int subCmd, QJsonObject data, const QString& reqIdKey) {
    if (!m_ws) return;
    const auto state = m_ws->state();
    if (state == QAbstractSocket::ConnectingState || (state == QAbstractSocket::ConnectedState && !m_realtimeReady)) {
        enqueuePendingWsFrame(cmd, subCmd, std::move(data), reqIdKey);
        return;
    }
    if (state != QAbstractSocket::ConnectedState) return;
    if (!reqIdKey.isEmpty()) data[reqIdKey] = QStringLiteral("req_%1").arg(m_wsRequestId++);
    if (cmd == 590 && !reqIdKey.isEmpty()) m_syncV2ReqId = data.value(reqIdKey).toString();
    if (cmd == 591 && !reqIdKey.isEmpty()) m_syncV2ReleaseReqId = data.value(reqIdKey).toString();
    if (cmd == 591 || cmd == 592) {
        ErrorCatalog::trace("phone-sync", QStringLiteral("ws send cmd=%1 %2").arg(cmd).arg(
                                              jsonShapeForLog(QJsonDocument(data).toJson(QJsonDocument::Compact))));
    }
    const QByteArray payload = QJsonDocument(data).toJson(QJsonDocument::Compact);
    QByteArray frame(4, '\0');
    frame[0] = 1;
    qToLittleEndian<quint16>(static_cast<quint16>(cmd), frame.data() + 1);
    frame[3] = static_cast<char>(subCmd);
    m_ws->sendBinaryMessage(frame + payload);
    if (cmd == 590) emit syncV2RequestSent();
}

QJsonObject ZaloSession::inAppLinkPayload(const QString& domain) {
    return QJsonObject{{QStringLiteral("data"), QJsonObject{{QStringLiteral("domain"), domain}}}};
}

bool ZaloSession::inAppLinkReplyOf(const QJsonObject& body, QString* reqId, int* err, QString* url) {
    const QJsonObject inner = body.value(QStringLiteral("data")).toObject();
    const QString id = inner.value(QStringLiteral("reqId")).toVariant().toString();
    if (id.isEmpty()) return false;
    const QJsonValue nested = inner.value(QStringLiteral("data"));
    const QJsonObject result = nested.isObject() ? nested.toObject() : inner;
    int code = result.value(QStringLiteral("err")).toVariant().toInt();
    if (code == 0) code = body.value(QStringLiteral("error_code")).toVariant().toInt();
    if (reqId) *reqId = id;
    if (err) *err = code;
    if (url) *url = code == 0 ? result.value(QStringLiteral("domain")).toString() : QString();
    return true;
}

int ZaloSession::inAppLinkTimeoutMs() const {
    const int configured = m_serverSettings.value(QStringLiteral("features")).toObject()
                               .value(QStringLiteral("inapp_payment")).toObject()
                               .value(QStringLiteral("action_timeout")).toVariant().toInt();
    return configured >= 1000 ? qMin(configured, 30000) : 2000;
}

QString ZaloSession::addInAppLinkWaiter(InAppLinkCallback cb, int timeoutMs) {
    const QString reqId = QStringLiteral("req_%1").arg(m_wsRequestId++);
    m_inAppLinkWaiters.insert(reqId, std::move(cb));
    QTimer::singleShot(timeoutMs, this, [this, reqId]() {
        const auto it = m_inAppLinkWaiters.find(reqId);
        if (it == m_inAppLinkWaiters.end()) return;
        const InAppLinkCallback waiter = it.value();
        m_inAppLinkWaiters.erase(it);
        ErrorCatalog::trace(QStringLiteral("kiki"), QStringLiteral("ws cmd=701 timed out"));
        if (waiter) waiter(InAppLinkResult::TimedOut, 0, QString());
    });
    return reqId;
}

bool ZaloSession::requestInAppLink(const QString& domain, InAppLinkCallback cb) {
    if (domain.isEmpty() || !m_ws || m_ws->state() != QAbstractSocket::ConnectedState || !m_realtimeReady) return false;
    QJsonObject data = inAppLinkPayload(domain);
    data.insert(QStringLiteral("reqId"), addInAppLinkWaiter(std::move(cb), inAppLinkTimeoutMs()));
    sendWs(kInAppLinkCmd, 0, std::move(data), QString());
    return true;
}

void ZaloSession::handleInAppLinkFrame(const QJsonObject& parsed) {
    const QJsonValue raw = parsed.value(QStringLiteral("data"));
    QJsonObject body = parsed;
    if (raw.isString()) {
        bool ok = false;
        const QByteArray json = ZaloCrypto::decodeEventData(raw.toString(), parsed.value(QStringLiteral("encrypt")).toInt(-1),
                                                            m_cipherKey, &ok);
        body = ok ? QJsonDocument::fromJson(json).object() : QJsonObject();
        if (body.isEmpty()) body = QJsonDocument::fromJson(raw.toString().toUtf8()).object();
    }
    if (!body.contains(QStringLiteral("error_code")) && parsed.contains(QStringLiteral("error_code")))
        body.insert(QStringLiteral("error_code"), parsed.value(QStringLiteral("error_code")));
    QString reqId;
    QString url;
    int err = 0;
    if (!inAppLinkReplyOf(body, &reqId, &err, &url)) return;
    const auto it = m_inAppLinkWaiters.find(reqId);
    if (it == m_inAppLinkWaiters.end()) return;
    const InAppLinkCallback waiter = it.value();
    m_inAppLinkWaiters.erase(it);
    const bool ok = err == 0 && !url.isEmpty();
    ErrorCatalog::trace(QStringLiteral("kiki"), QStringLiteral("ws cmd=701 err=%1 link=%2").arg(err).arg(ok ? QStringLiteral("yes") : QStringLiteral("no")));
    if (waiter) waiter(ok ? InAppLinkResult::Ok : InAppLinkResult::Failed, err, url);
}

void ZaloSession::resetWsInbox() {
    m_wsInbox.clear();
    ++m_wsInboxGen;
}

void ZaloSession::drainWsInbox() {
    while (!m_wsInbox.empty() && m_wsInbox.front()->ready) {
        const std::shared_ptr<WsInboxEntry> entry = m_wsInbox.front();
        m_wsInbox.pop_front();
        handleWsFrame(*entry);
    }
}

void ZaloSession::onWsBinary(const QByteArray& frame) {
    m_pongWatchdog.stop();
    if (frame.size() < 4) return;
    constexpr qsizetype kWsOffloadBytes = 32 * 1024;
    if (frame.size() <= kWsOffloadBytes) {
        if (m_wsInbox.empty()) {
            handleWsFrame(WsInboxEntry{frame});
            return;
        }
        auto entry = std::make_shared<WsInboxEntry>();
        entry->frame = frame;
        m_wsInbox.push_back(entry);
        drainWsInbox();
        return;
    }
    auto entry = std::make_shared<WsInboxEntry>();
    entry->frame = frame;
    entry->ready = false;
    entry->key = m_cipherKey;
    m_wsInbox.push_back(entry);
    QPointer<ZaloSession> self(this);
    const quint64 gen = m_wsInboxGen;
    QThreadPool::globalInstance()->start([self, entry, frame, key = entry->key, gen]() {
        const QJsonObject parsed = QJsonDocument::fromJson(frame.mid(4)).object();
        bool ok = false;
        QByteArray json;
        if (!key.isEmpty() && parsed.value("data").isString()) {
            json = ZaloCrypto::decodeEventData(parsed.value("data").toString(), parsed.value("encrypt").toInt(-1), key, &ok);
        }
        const QJsonObject jsonData = ok ? QJsonDocument::fromJson(json).object().value("data").toObject() : QJsonObject();
        ZaloSession* target = self.data();
        if (!target) return;
        QMetaObject::invokeMethod(target, [self, entry, parsed, json, jsonData, ok, gen]() {
            if (!self || gen != self->m_wsInboxGen) return;
            entry->parsed = parsed;
            entry->json = json;
            entry->jsonData = jsonData;
            entry->jsonOk = ok;
            entry->preDecoded = true;
            entry->ready = true;
            self->drainWsInbox();
        }, Qt::QueuedConnection);
    });
}

void ZaloSession::handleWsFrame(const WsInboxEntry& entry) {
    const QByteArray& frame = entry.frame;
    const int version = static_cast<quint8>(frame.at(0));
    const int cmd = qFromLittleEndian<quint16>(frame.constData() + 1);
    const int subCmd = static_cast<quint8>(frame.at(3));
    const QJsonObject parsed = entry.preDecoded ? entry.parsed : QJsonDocument::fromJson(frame.mid(4)).object();
    if (parsed.isEmpty() || version != 1) return;

    if (cmd == 1 && subCmd == 1 && parsed.contains("key")) {
        m_cipherKey = parsed.value("key").toString();
        m_serverQueues.clear();
        m_pullPages.clear();
        m_catchUpCmds.clear();
        m_pullRequested.clear();
        if (parsed.value("data").isString()) {
            bool authOk = false;
            const QByteArray body = ZaloCrypto::decodeEventData(parsed.value("data").toString(),
                                                                parsed.value("encrypt").toInt(-1), m_cipherKey, &authOk);
            if (authOk) m_serverQueues = queuesFromAuth(QJsonDocument::fromJson(body).object());
        }
        const int interval = m_serverSettings.value("features").toObject().value("socket").toObject()
                                 .value("ping_interval").toInt(60000);
        m_pingTimer.start(qMax(10000, interval));
        m_wsAuthedAt.start();
        m_wsAuthRefusals = 0;
        m_realtimeReady = true;
        emit realtimeStateChanged(true);
        pullServerQueues();
        const auto queued = std::exchange(m_pendingWsFrames, {});
        for (const auto& f : queued) sendWs(f.cmd, f.subCmd, f.data, f.reqIdKey);
        return;
    }
    if (cmd == 1 && subCmd == 1 && isWsAuthRefusalCode(wsFrameErrorCode(parsed))) {
        onWsAuthRefused(wsFrameErrorCode(parsed));
        return;
    }
    if (cmd == 3000) {
        m_replacedByOtherClient = true;
        emit realtimeReplaced();
        QMetaObject::invokeMethod(this, [this]() {
            if (m_ws) m_ws->close(3000);
        }, Qt::QueuedConnection);
        return;
    }

    if (cmd == kInAppLinkCmd) {
        handleInAppLinkFrame(parsed);
        return;
    }

    if (cmd == 590 || cmd == 591 || cmd == 592) {
        QByteArray detail;
        bool decOk = false;
        if (parsed.value("data").isString()) {
            detail = ZaloCrypto::decodeEventData(parsed.value("data").toString(),
                                                 parsed.value("encrypt").toInt(-1), m_cipherKey, &decOk);
        }
        if (!decOk) detail = QJsonDocument(parsed).toJson(QJsonDocument::Compact);
        const QJsonObject ack = cmd == 592 ? QJsonObject()
                                : parsed.value("data").isObject() ? parsed.value("data").toObject()
                                                                  : QJsonDocument::fromJson(detail).object();
        if (cmd == 590) {
            QString reqId;
            int err = 0;
            if (syncV2AckOf(ack, &reqId, &err) && !m_syncV2ReqId.isEmpty() && reqId == m_syncV2ReqId) {
                m_syncV2ReqId.clear();
                emit syncV2RequestAcked(err);
            }
        }
        ErrorCatalog::trace("phone-sync", QStringLiteral("ws cmd=%1 sub=%2 %3").arg(cmd).arg(subCmd).arg(jsonShapeForLog(detail)));
        if (cmd == 591) {
            QString reqId;
            int err = 0;
            if (syncV2AckOf(ack, &reqId, &err)) emit syncV2ReleaseAcked(reqId);
        }
        return;
    }

    const bool userLive = (cmd == 501 || cmd == 551) && subCmd == 0;
    const bool groupLive = cmd == 521 && subCmd == 0;
    const bool userOld = cmd == 510 && subCmd == 1;
    const bool groupOld = cmd == 511 && subCmd == 1;
    const bool offlineMsgs = cmd == 513 || cmd == 514 || cmd == 515 || cmd == 517 || cmd == 518 || cmd == 534
                             || cmd == 570;

    auto isKnownCommand = [cmd, userLive, groupLive, userOld, groupOld, offlineMsgs]() -> bool {
        if (userLive || groupLive || userOld || groupOld || offlineMsgs) return true;
        switch (cmd) {
        case 502: case 522: case 533:
        case 601: case 602: case 603: case 604:
        case 610: case 611: case 612:
            return true;
        default:
            return false;
        }
    };
    if (cmd == 617) emit friendListChanged();
    if (cmd == 620) emit cloudPushReceived();
    if (!isKnownCommand()) {
        if (!m_inAppLinkWaiters.isEmpty()) handleInAppLinkFrame(parsed);
        QJsonArray points;
        if (entry.preDecoded && entry.key == m_cipherKey) {
            if (entry.jsonOk) points = readPointsOf(entry.jsonData);
        } else {
            bool decoded = false;
            const QByteArray raw = ZaloCrypto::decodeEventData(parsed.value("data").toString(),
                                                               parsed.value("encrypt").toInt(-1), m_cipherKey, &decoded);
            if (decoded) points = readPointsOf(QJsonDocument::fromJson(raw).object().value("data").toObject());
        }
        if (!points.isEmpty()) {
            emit readPointsReceived(points);
        }
        return;
    }

    const bool reuse = entry.preDecoded && entry.key == m_cipherKey;
    bool ok = reuse && entry.jsonOk;
    const QByteArray json = reuse ? entry.json
                                  : ZaloCrypto::decodeEventData(parsed.value("data").toString(),
                                                                parsed.value("encrypt").toInt(-1), m_cipherKey, &ok);
    if (!ok) return;
    const QJsonObject data = reuse ? entry.jsonData : QJsonDocument::fromJson(json).object().value("data").toObject();

    if (cmd == 533) {
        if (data.contains("queueId") && data.contains("ids")) {
            sendWs(570, 0, {{"queueId", data.value("queueId")}, {"ids", data.value("ids")}, {"lastId", "1"}},
                   QStringLiteral("reqId"));
        }
        return;
    }

    const int queueKey = (cmd << 8) | subCmd;
    const QJsonObject next = nextPullPage(data, cmd, subCmd, m_pullRequested.value(queueKey));
    const bool replayed = m_catchUpCmds.contains(cmd) && !isHistoryQueue(cmd, subCmd);
    if (next.isEmpty()) m_catchUpCmds.remove(cmd);
    if (!isHistoryQueue(cmd, subCmd)) {
        const QJsonValue cursor = extractQueueCursor(data, cmd, subCmd);
        if (isValidQueueCursor(cursor)) {
            const QJsonValue existing = m_queueCursors.value(queueKey);
            quint64 oldNum = 0;
            quint64 newNum = 0;
            const bool hasOld = parseCursorUint64(existing, &oldNum);
            const bool hasNew = parseCursorUint64(cursor, &newNum);
            if (!hasOld || (hasNew && newNum >= oldNum)) {
                m_queueCursors.insert(queueKey, cursor);
                scheduleQueueCursorSave();
            }
        }
    }
    if (!next.isEmpty()) {
        int& pages = m_pullPages[queueKey];
        if (pages++ < kMaxPullPages) {
            m_pullRequested.insert(queueKey, next.value("lastId"));
            sendWs(cmd, subCmd, next, isHistoryQueue(cmd, subCmd) ? QStringLiteral("req_id") : QStringLiteral("reqId"));
        } else {
            m_pullPages.remove(queueKey);
            m_pullRequested.remove(queueKey);
        }
    } else {
        m_pullPages.remove(queueKey);
        m_pullRequested.remove(queueKey);
    }

    const QJsonArray readPoints = readPointsOf(data);
    const auto flushReadPoints = qScopeGuard([this, &readPoints, cmd, subCmd]() {
        if (readPoints.isEmpty()) return;
        emit readPointsReceived(readPoints);
    });

    if (userLive || groupLive || userOld || groupOld) {
        const bool isGroup = groupLive || groupOld;
        QJsonArray rawMsgs = data.value(isGroup ? "groupMsgs" : "msgs").toArray();
        if (userLive) {
            for (const QJsonValue& v : officialMessagesOf(data)) rawMsgs.append(v);
        }
        const QJsonArray msgs = splitReactionMessages(rawMsgs, isGroup, userLive || groupLive);
        if (!msgs.isEmpty() || userOld || groupOld) emit messagesReceived(msgs, isGroup, userOld || groupOld);
        return;
    }
    if (offlineMsgs) {
        emitMessageBuckets(data, false);
        return;
    }

    if (cmd == 612 || cmd == 610 || cmd == 611) {
        emitReactionArrays(data, cmd != 611, cmd != 610, cmd == 612);
        return;
    }

    if (cmd == 602) {
        for (const QJsonValue& v : data.value("actions").toArray()) {
            const QJsonObject action = v.toObject();
            if (jsonStringIs(action.value("act_type"), QLatin1StringView("online_status"))) {
                if (const auto presence = presenceOfAction(action)) {
                    emit presenceReceived(presence->userId, presence->lastOnline, presence->online);
                }
                continue;
            }
            if (!jsonStringIs(action.value("act_type"), QLatin1StringView("typing"))) continue;
            QString rawData = action.value("data").toString().trimmed();
            if (!rawData.startsWith('{') && !rawData.isEmpty()) rawData = "{" + rawData + "}";
            const QJsonObject t = QJsonDocument::fromJson(rawData.toUtf8()).object();
            const bool isGroup = jsonStringIs(action.value("act"), QLatin1StringView("gtyping"));
            const QString uid = t.value("uid").toVariant().toString();
            emit typingReceived(isGroup ? t.value("gid").toVariant().toString() : uid, uid, isGroup);
        }
        return;
    }

    if (cmd == 502 || cmd == 522) {
        for (const QJsonValue& v : data.value("delivereds").toArray()) {
            const QJsonObject del = v.toObject();
            const QString thread = del.value(cmd == 522 ? "groupId" : "idTo").toVariant().toString();
            const QString msgId = del.value("msgId").toVariant().toString();
            if (!thread.isEmpty() && !msgId.isEmpty()) {
                emit deliveredReceived(thread, msgId, cmd == 522);
            } else if (!thread.isEmpty() && msgId.isEmpty() && cmd == 502) {
                qint64 ts = del.value("ts").toVariant().toLongLong();
                if (ts <= 0) ts = del.value("dTs").toVariant().toLongLong();
                if (ts <= 0) ts = del.value("deliveredTs").toVariant().toLongLong();
                if (ts > 0) emit deliveredTsReceived(thread, ts, false);
            }
        }
        if (cmd == 502) {
            for (const QJsonValue& v : data.value("seens").toArray()) {
                const QPair<QString, QString> seen = seenTargetOf(v.toObject(), m_uid);
                const QString& thread = seen.first;
                const QString& msgId = seen.second;
                if (thread.isEmpty() || msgId.isEmpty()) continue;
                emit seenReceived(thread, msgId, thread, false);
            }
        } else {
            for (const QJsonValue& v : data.value("groupSeens").toArray()) {
                const QJsonObject seen = v.toObject();
                const QString groupId = seen.value("groupId").toVariant().toString();
                const QString msgId = seen.value("msgId").toVariant().toString();
                if (groupId.isEmpty() || msgId.isEmpty()) continue;
                for (const QJsonValue& u : seen.value("seenUids").toArray()) {
                    const QString uid = u.toVariant().toString();
                    if (uid.isEmpty()) continue;
                    emit seenReceived(groupId, msgId, uid, true);
                }
            }
        }
        return;
    }

    if (cmd == 601 || cmd == 603 || cmd == 604) {
        handleControls(data.value("controls").toArray(), replayed);
        handleGroupEvents(data.value("groupEvents").toArray(), replayed);
        emitReactionArrays(data, true, true, true);
    }
}

void ZaloSession::emitReactionArrays(const QJsonObject& data, bool users, bool groups, bool live) {
    auto normalise = [](const QJsonArray& in) {
        QJsonArray out;
        for (const QJsonValue& v : in) {
            QJsonObject r = v.toObject();
            if (r.value("content").isString())
                r["content"] = QJsonDocument::fromJson(r.value("content").toString().toUtf8()).object();
            out.append(r);
        }
        return out;
    };
    if (users) {
        const QJsonArray reacts = normalise(data.value("reacts").toArray());
        if (!reacts.isEmpty()) emit reactionsReceived(reacts, false, live);
    }
    if (groups) {
        const QJsonArray reactGroups = normalise(data.value("reactGroups").toArray());
        if (!reactGroups.isEmpty()) emit reactionsReceived(reactGroups, true, live);
    }
}

QJsonArray ZaloSession::splitReactionMessages(const QJsonArray& msgs, bool isGroup, bool live) {
    QJsonArray kept, reactions;
    for (const QJsonValue& v : msgs) {
        const QJsonObject m = v.toObject();
        if (!jsonStringIs(m.value("msgType"), QLatin1StringView("chat.reaction"))) {
            kept.append(v);
            continue;
        }
        QJsonValue content = m.value("content");
        QJsonObject c = content.isString() ? QJsonDocument::fromJson(content.toString().toUtf8()).object() : content.toObject();
        if (c.value("params").isString()) {
            const QJsonObject inner = QJsonDocument::fromJson(c.value("params").toString().toUtf8()).object();
            if (inner.contains("rMsg")) c = inner;
        }
        if (!c.contains("rMsg")) continue;
        QJsonObject r = m;
        r["content"] = c;
        reactions.append(r);
    }
    if (!reactions.isEmpty()) emit reactionsReceived(reactions, isGroup, live);
    return kept;
}

void ZaloSession::emitMessageBuckets(const QJsonObject& data, bool isOld) {
    QJsonArray users = data.value("msgs").toArray();
    for (const QJsonValue& v : officialMessagesOf(data)) users.append(v);
    users = splitReactionMessages(users, false, false);
    const QJsonArray groups = splitReactionMessages(data.value("groupMsgs").toArray(), true, false);
    emitReactionArrays(data, true, true, false);
    if (!users.isEmpty()) emit messagesReceived(users, false, isOld);
    if (!groups.isEmpty()) emit messagesReceived(groups, true, isOld);
}

void ZaloSession::handleControls(const QJsonArray& controls, bool replayed) {
    for (const QJsonValue& v : controls) {
        const QJsonValue rawContent = v.toObject().value("content");
        const QJsonObject content = rawContent.isString()
            ? QJsonDocument::fromJson(rawContent.toString().toUtf8()).object()
            : rawContent.toObject();
        const QString type = content.value("act_type").toString();
        if (type == "file_done" || type == "voice_aac_success") {
            const QString fileId = content.value("fileId").toVariant().toString();
            const QJsonValue raw = content.value("data");
            QJsonObject fileData = raw.isString()
                ? QJsonDocument::fromJson(raw.toString().toUtf8()).object() : raw.toObject();
            if (type == "voice_aac_success") {
                if (!fileData.contains("amr") && fileData.contains("5")) fileData.insert("amr", fileData.value("5"));
                if (!fileData.contains("aac") && fileData.contains("6")) fileData.insert("aac", fileData.value("6"));
            }
            auto waiter = m_uploadWaiters.take(fileId);
            if (waiter) {
                waiter(fileData);
            } else if (!fileId.isEmpty()) {
                m_earlyFileDone.insert(fileId, fileData);
                QTimer::singleShot(120000, this, [this, fileId]() { m_earlyFileDone.remove(fileId); });
            }
        } else if (type == "voip") {
            emit voipControlReceived(content);
        } else if (type == "syncmsgmb" || type == "transfer_msg" || type == "transfer_sync2"
                   || type == "transfer_after_login") {
            emit mobileSyncControlReceived(content);
        } else if (type == "fr") {
            const QString act = content.value("act").toString();
            if (act == "pin_create" || act == "pin_unpin") {
                QJsonValue cdata = content.value("data");
                const QString raw = cdata.toString().trimmed();
                if (raw.startsWith('{') || raw.startsWith('[')) {
                    const QJsonDocument doc = QJsonDocument::fromJson(raw.toUtf8());
                    cdata = doc.isArray() ? QJsonValue(doc.array()) : QJsonValue(doc.object());
                }
                emit controlReceived("pin_board", act, cdata, replayed);
            } else if (act != "req") {
                QJsonValue parsedData = content.value("data");
                if (parsedData.isString()) {
                    const QString raw = parsedData.toString().trimmed();
                    if (raw.startsWith('{') || raw.startsWith('[')) {
                        QJsonParseError err;
                        const QJsonDocument doc = QJsonDocument::fromJson(raw.toUtf8(), &err);
                        if (err.error == QJsonParseError::NoError && !doc.isNull()) {
                            parsedData = doc.isArray() ? QJsonValue(doc.array()) : QJsonValue(doc.object());
                        }
                    }
                }
                emit friendEventReceived(act, parsedData);
            }
        } else if (!type.isEmpty()) {
            QJsonValue data = content.value("data");
            const QString raw = data.toString().trimmed();
            if (raw.startsWith('{') || raw.startsWith('[')) {
                const QJsonDocument doc = QJsonDocument::fromJson(raw.toUtf8());
                data = doc.isArray() ? QJsonValue(doc.array()) : QJsonValue(doc.object());
            }
            emit controlReceived(type, content.value("act").toString(), data, replayed);
        }
    }
}

void ZaloSession::handleGroupEvents(const QJsonArray& events, bool replayed) {
    for (const QJsonValue& v : events) {
        const QJsonObject node = v.toObject();
        const QJsonValue raw = node.value("data");
        QJsonObject payload = raw.isString()
            ? QJsonDocument::fromJson(raw.toString().toUtf8()).object() : raw.toObject();
        if (payload.isEmpty()) continue;

        QString outer = node.value("act_type").toString();
        if (outer.isEmpty()) outer = node.value("act").toString();
        QString inner = payload.value("act").toString();
        if (inner.isEmpty()) inner = payload.value("act_type").toString();
        if (inner.isEmpty()) inner = payload.value("type").toString();
        inner = inner.trimmed().toLower();
        outer = outer.trimmed().toLower();
        const QString act = (!inner.isEmpty() && inner != "group_event") ? inner : outer;
        if (act != "update" && act != "update_avatar") continue;

        QJsonValue gid = payload.value("groupId");
        if (gid.isUndefined()) gid = payload.value("group_id");
        if (gid.isUndefined()) gid = payload.value("grid");
        if (gid.isUndefined()) gid = node.value("groupId");
        if (gid.isUndefined()) gid = node.value("grid");
        if (gid.isUndefined()) continue;
        payload.insert("groupId", gid);

        emit controlReceived("group", act, QJsonValue(payload), replayed);
    }
}

}

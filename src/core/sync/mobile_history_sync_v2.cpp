#include "mobile_history_sync.h"
#include "mobile_history_sync_internal.h"

#include "core/base/memory_tuning.h"
#include "network/error_catalog.h"
#include "network/zalo_session.h"
#include "sync/v2/sync_v2_crypto.h"
#include "sync/v2/sync_v2_frames.h"

#include <algorithm>
#include <memory>
#include <utility>

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QNetworkReply>
#include <QPointer>
#include <QRandomGenerator>
#include <QScopeGuard>
#include <QSettings>
#include <QStandardPaths>
#include <QThreadPool>
#include <QTimer>
#include <QUuid>
#include <QtEndian>

namespace Zalos::Core::Sync {

using namespace Detail;

void MobileHistorySync::onV2SessionInfoMissing() {
    log(QStringLiteral("v2 session info missing: queued=%1 seen=%2 retries=%3")
            .arg(m_v2DownloadQueue.size()).arg(m_v2SeenBatchIdxs.size()).arg(m_v2SessionRetries));
    m_v2DownloadQueue.clear();
    if (m_v2Phase == V2Phase::Message && v2CanRetrySession(m_v2SessionRetries)) {
        ++m_v2SessionRetries;
        m_v2ConvCursor = m_v2SessionStart;
        sendNextV2MessageSession();
        return;
    }
    endV2OnStall(L("Điện thoại không gửi thông tin cần để đọc tin nhắn. Hãy mở Zalo trên điện thoại rồi bấm Đồng bộ lại.",
                   "The phone did not send the details needed to read the messages. Open Zalo on your phone and choose Sync again."));
}

void MobileHistorySync::beginV2ImportForTesting(const QVector<V2::ParsedSyncV2Conversation>& convs,
                                                const V2::SessionRecord& session, const QString& ownGlobalId,
                                                const QString& ownUid, const QHash<QString, QString>& ids) {
    cancel();
    resetV2Run();
    m_myNoisedUid = ownUid;
    m_myPlainUid = ownGlobalId;
    m_v2OwnGlobalId = ownGlobalId;
    m_ids = ids;
    m_v2Session = session;
    m_v2HasSession = true;
    m_v2Phase = V2Phase::Message;
    m_v2PendingConvs = convs;
    m_v2ConvCursor = int(convs.size());
    m_state = PhonePreparing;
}

QString MobileHistorySync::receiveV2BatchForTesting(const QByteArray& bytes, bool last) {
    const QString path = QDir(v2WorkDir()).filePath(QStringLiteral("v2-%1.bin").arg(++m_v2SpoolSeq));
    if (!spoolV2Batch(path, bytes)) return {};
    m_v2SeenBatchIdxs.insert(int(m_v2SeenBatchIdxs.size()));
    if (last) {
        m_v2SawLastBatch = true;
        m_v2ExpectedBatches = int(m_v2SeenBatchIdxs.size());
    }
    m_v2Spooled.append(path);
    pumpV2();
    return path;
}

void MobileHistorySync::beginV2MessageSessionForTesting(int conversations, int sessionStart, int retries) {
    m_v2Active = true;
    m_v2Phase = V2Phase::Message;
    m_v2PendingConvs.resize(conversations);
    m_v2SessionStart = sessionStart;
    m_v2ConvCursor = qMin(conversations, sessionStart + 30);
    m_v2SessionRetries = retries;
    m_state = PhonePreparing;
}

V2::KeyPair MobileHistorySync::loadOrCreateV2IdentityKey() const {
    QSettings settings;
    const QString scopedPrefix = m_myNoisedUid.isEmpty()
                                     ? QStringLiteral("sync_v2/")
                                     : QStringLiteral("sync_v2/%1/").arg(m_myNoisedUid);
    QByteArray pub = QByteArray::fromHex(settings.value(scopedPrefix + QLatin1String("ik_pub")).toByteArray());
    QByteArray priv = QByteArray::fromHex(settings.value(scopedPrefix + QLatin1String("ik_priv")).toByteArray());
    if (pub.size() == 33 && priv.size() == 32) return {pub, priv};
    if (!m_myNoisedUid.isEmpty()) {
        pub = QByteArray::fromHex(settings.value("sync_v2/ik_pub").toByteArray());
        priv = QByteArray::fromHex(settings.value("sync_v2/ik_priv").toByteArray());
        if (pub.size() == 33 && priv.size() == 32) {
            settings.setValue(scopedPrefix + QLatin1String("ik_pub"), pub.toHex());
            settings.setValue(scopedPrefix + QLatin1String("ik_priv"), priv.toHex());
            settings.remove("sync_v2/ik_pub");
            settings.remove("sync_v2/ik_priv");
            return {pub, priv};
        }
    }
    const V2::KeyPair kp = V2::generateKeyPair();
    if (kp.pub.size() == 33 && kp.priv.size() == 32) {
        settings.setValue(scopedPrefix + QLatin1String("ik_pub"), kp.pub.toHex());
        settings.setValue(scopedPrefix + QLatin1String("ik_priv"), kp.priv.toHex());
    }
    return kp;
}

void MobileHistorySync::startV2Fallback(const QString& why) {
    if (!m_session || m_v2Active) return;
    log(QStringLiteral("starting sync v2 fallback: %1").arg(why));

    if (!m_keys.publicKeyBase64.isEmpty()) {
        m_session->cancelPullMobileMessages(m_pcName, m_keys.publicKeyBase64,
                                            [](bool, const QJsonValue&, const QString&, int) {});
        m_keys = {};
    }

    m_v2Ik = loadOrCreateV2IdentityKey();
    m_v2Ek = V2::generateKeyPair();
    if (m_v2Ik.pub.size() != 33 || m_v2Ik.priv.size() != 32 ||
        m_v2Ek.pub.size() != 33 || m_v2Ek.priv.size() != 32) {
        fail(L("Không chuẩn bị được kết nối an toàn với điện thoại. Vui lòng thử lại.", "Couldn't prepare a secure connection to the phone. Please try again."));
        return;
    }

    resetV2Run();

    setState(WaitingConfirm,
             L("Đã gửi yêu cầu. Mở Zalo trên điện thoại và bấm Đồng ý để chuyển tin nhắn.",
               "Request sent. Open Zalo on your phone and tap Allow to transfer messages."),
             10);

    const quint64 gen = m_generation;
    m_session->encryptToGlobalIds({m_myNoisedUid}, [this, gen](bool ok, const QJsonValue& data, const QString&, int) {
        if (gen != m_generation || !m_v2Active) return;
        m_v2OwnGlobalId = ok ? Network::ZaloSession::globalIdMapOf(data).value(m_myNoisedUid) : QString();
        if (m_v2OwnGlobalId.isEmpty()) {
            fail(L("Không đối chiếu được tài khoản với máy chủ Zalo.", "Couldn't match your account with Zalo's servers."));
            return;
        }
        m_myPlainUid = m_v2OwnGlobalId;
        sendV2ConversationRequest();
    });
}

void MobileHistorySync::resetV2Run() {
    resetV2State();
    m_v2Active = true;
    m_v2OwnGlobalId.clear();
    m_v2PartialSessions = 0;
    m_v2SessionRetries = 0;
    m_v2SpoolSeq = 0;
    m_v2PeakRows = 0;
    m_sessionTicks0 = 0;
    m_sessionConvert0 = m_sessionSave0 = 0;
    m_sessionFailed0 = 0;
    m_lastProgress = 0;
    resetImportCounters(true);
}

void MobileHistorySync::sendV2ConversationRequest() {
    const QJsonArray queries{QJsonObject{
        {"partition", QStringLiteral("")},
        {"from", 0},
        {"to", qint64(9007199254740991LL)},
        {"limit", qint64(2147483647LL)},
    }};
    sendV2SessionRequest(QStringLiteral("conversation"), 0, queries, 0, true);
}

void MobileHistorySync::releaseV2Sessions(int reason) {
    if (!m_v2OpenSyncIds.isEmpty()) {
        log(QStringLiteral("v2 release sessions=%1 reason=%2").arg(m_v2OpenSyncIds.size()).arg(reason));
    }
    const QStringList ids = std::exchange(m_v2OpenSyncIds, {});
    m_v2ConversationSyncId.clear();
    if (!m_session || ids.isEmpty()) return;
    const QPointer<Network::ZaloSession> session = m_session;
    runInSequence(int(ids.size()), [session, ids, reason](int k, std::function<void()> next) {
        if (!session) return;
        auto conn = std::make_shared<QMetaObject::Connection>();
        auto done = std::make_shared<bool>(false);
        auto proceed = [conn, done, next]() {
            if (*done) return;
            *done = true;
            QObject::disconnect(*conn);
            next();
        };
        auto expected = std::make_shared<QString>();
        *conn = QObject::connect(session, &Network::ZaloSession::syncV2ReleaseAcked, session,
                                 [expected, proceed](const QString& reqId) {
                                     if (!expected->isEmpty() && reqId == *expected) proceed();
                                 });
        QTimer::singleShot(kReleaseAckMs, session, proceed);
        session->sendSyncV2Release(ids.at(k), reason);
        *expected = session->lastSyncV2ReleaseReqId();
    });
}

void MobileHistorySync::releaseV2ConversationSession() {
    if (m_v2ConversationSyncId.isEmpty()) return;
    if (m_session) m_session->sendSyncV2Release(m_v2ConversationSyncId, 1);
    m_v2OpenSyncIds.removeAll(m_v2ConversationSyncId);
    m_v2ConversationSyncId.clear();
}

void MobileHistorySync::sendV2SessionRequest(const QString& type, int priority, const QJsonArray& queries,
                                             int ussidx, bool firstOfPhase) {
    if (!m_session) return;
    static constexpr char kBase62[] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz";
    m_v2SyncId.clear();
    m_v2SyncId.reserve(32);
    for (int i = 0; i < 32; ++i) {
        m_v2SyncId.append(QLatin1Char(kBase62[QRandomGenerator::global()->bounded(62)]));
    }
    m_v2Session = {};
    m_v2HasSession = false;
    m_v2SawLastBatch = false;
    m_v2InFlightDownload = false;
    m_v2WakeUpSent = false;
    m_v2AwaitingAck = false;
    m_v2ExpectedBatches = -1;
    m_v2SeenBatchIdxs.clear();
    m_v2SeenUrls.clear();
    m_v2DownloadQueue.clear();

    m_v2Request = QJsonObject{
        {"syncId", m_v2SyncId},
        {"syncType", 0},
        {"ek", QString::fromLatin1(m_v2Ek.pub.toBase64())},
        {"ik", QString::fromLatin1(m_v2Ik.pub.toBase64())},
        {"toDevice", 0},
        {"tempKey", firstOfPhase ? m_mobileTempKey : QString()},
        {"deviceName", m_pcName},
        {"req", QJsonObject{
                    {"type", type},
                    {"priority", priority},
                    {"queries", queries},
                    {"batchSize", 2000},
                }},
        {"ver", 1},
        {"ussidx", ussidx},
    };
    m_v2AwaitingLink = false;
    m_v2AckLost = false;
    m_v2Answered = false;
    m_v2Resends = 0;

    m_v2OpenSyncIds.append(m_v2SyncId);
    if (type == QLatin1String("conversation")) m_v2ConversationSyncId = m_v2SyncId;
    log(QStringLiteral("v2 590 request type=%1 ussidx=%2 queries=%3 sync=%4")
            .arg(type).arg(ussidx).arg(queries.size()).arg(m_v2SyncId.left(8)));
    dispatchV2Request();
}

void MobileHistorySync::dispatchV2Request() {
    ++m_generation;
    armTimeout(v2RequestWait(m_v2Request.value("req").toObject().value("type").toString()));
    m_v2AwaitingAck = true;
    const bool wsSent = m_session->sendSyncV2Request(m_v2SyncId, m_v2Request);
    log(QStringLiteral("v2 590 sent sync=%1 ws=%2 resends=%3").arg(m_v2SyncId.left(8)).arg(wsSent).arg(m_v2Resends));
    if (wsSent) return;
    m_v2AwaitingAck = false;
    waitForV2Link();
}

void MobileHistorySync::waitForV2Link() {
    if (m_v2Resends >= kMaxV2RequestResends) {
        failV2LinkWait();
        return;
    }
    log(QStringLiteral("v2 590 waits for the connection: sync=%1 ack_lost=%2").arg(m_v2SyncId.left(8)).arg(m_v2AckLost));
    m_v2AwaitingLink = true;
    armTimeout(Wait::Link);
    m_v2StatusBeforeLink = m_lastStatus;
    setState(m_state,
             L("Mất kết nối tới máy chủ Zalo. Đang chờ kết nối lại để tiếp tục đồng bộ...",
               "Lost the connection to Zalo. Waiting to reconnect and continue the sync..."),
             m_lastProgress);
}

void MobileHistorySync::leaveV2LinkWait() {
    m_v2AwaitingLink = false;
    setState(m_state, std::exchange(m_v2StatusBeforeLink, QString()), m_lastProgress);
}

void MobileHistorySync::resendV2Request() {
    if (!m_v2Active || !m_v2AwaitingLink || !m_session || !m_session->isRealtimeConnected()) return;
    ++m_v2Resends;
    leaveV2LinkWait();
    dispatchV2Request();
}

void MobileHistorySync::failV2LinkWait() {
    m_v2AwaitingLink = false;
    if (m_v2AckLost) {
        endV2Unacknowledged();
        return;
    }
    fail(L("Chưa kết nối được máy chủ Zalo để gửi yêu cầu đồng bộ. Vui lòng thử lại.",
           "Not connected to Zalo's servers yet, so the sync request couldn't be sent. Please try again."));
}

void MobileHistorySync::noteV2Answer() {
    m_v2Answered = true;
    if (!m_v2AwaitingLink) return;
    log(QStringLiteral("v2 590 answered while waiting for the connection: sync=%1").arg(m_v2SyncId.left(8)));
    armTimeout(m_v2Phase == V2Phase::Conversation ? Wait::FirstConfirm : Wait::Confirm);
    leaveV2LinkWait();
}

void MobileHistorySync::onRealtimeStateChanged(bool connected) {
    if (!m_v2Active) return;
    if (m_v2AwaitingAck) {
        m_v2AwaitingAck = false;
        if (m_v2Answered) return;
        m_v2AckLost = true;
        waitForV2Link();
    }
    if (!connected || !m_v2AwaitingLink) return;
    const quint64 gen = m_generation;
    QTimer::singleShot(kLinkSettleMs, this, [this, gen]() {
        if (gen == m_generation) resendV2Request();
    });
}

void MobileHistorySync::endV2Unacknowledged() {
    endV2OnStall(L("Máy chủ Zalo không nhận yêu cầu đồng bộ. Hãy thử lại sau.",
                   "Zalo's server did not accept the sync request. Try again later."));
}

void MobileHistorySync::onV2RequestSent() {
    if (!m_v2Active || !m_v2AwaitingAck) return;
    const quint64 gen = m_generation;
    QTimer::singleShot(v2AckTimeoutMs(), this, [this, gen]() {
        if (gen != m_generation || !m_v2Active || !m_v2AwaitingAck) return;
        m_v2AwaitingAck = false;
        log(QStringLiteral("v2 590 no ack within %1 ms").arg(v2AckTimeoutMs()));
        endV2Unacknowledged();
    });
}

void MobileHistorySync::sendNextV2MessageSession() {
    constexpr int kMaxQueriesPerRequest = 30;
    if (!m_v2Active || !m_session || m_v2ConvCursor >= m_v2PendingConvs.size()) return;

    m_v2Ek = V2::generateKeyPair();
    if (m_v2Ek.pub.size() != 33 || m_v2Ek.priv.size() != 32) {
        fail(L("Không chuẩn bị được kết nối an toàn với điện thoại. Vui lòng thử lại.", "Couldn't prepare a secure connection to the phone. Please try again."));
        return;
    }

    const bool firstMessageSession = m_v2ConvCursor == 0;
    m_v2SessionStart = m_v2ConvCursor;
    m_v2SessionPartial = false;
    QJsonArray queries;
    const int end = qMin(static_cast<int>(m_v2PendingConvs.size()), m_v2ConvCursor + kMaxQueriesPerRequest);
    for (int i = m_v2ConvCursor; i < end; ++i) {
        const auto& conv = m_v2PendingConvs.at(i);
        const QString partition = v2PartitionOf(conv);
        qint64 fromTs = 0;
        qint64 toTs = 0;
        v2QueryRange(conv.lastTs, m_v2Checkpoints.value(partition), &fromTs, &toTs);
        queries.append(QJsonObject{
            {"partition", partition},
            {"from", fromTs},
            {"to", toTs},
            {"limit", qint64(2147483647LL)},
        });
    }
    m_v2ConvCursor = end;
    ++m_v2UssIdx;

    const int progress = v2MessageSessionProgress(m_v2ConvCursor - static_cast<int>(queries.size()),
                                                        static_cast<int>(m_v2PendingConvs.size()));
    setState(PhonePreparing,
             L("Đang tải tin nhắn từng hội thoại (%1/%2)...",
               "Fetching messages for each conversation (%1/%2)...")
                 .arg(m_v2ConvCursor).arg(m_v2PendingConvs.size()),
             progress);

    sendV2SessionRequest(QStringLiteral("message"), 2, queries, m_v2UssIdx, firstMessageSession);
}

void MobileHistorySync::handleV2Control(const QString& act, const QJsonObject& data) {
    if (!m_v2Active || !m_session) return;
    const QString syncId = data.value("syncId").toString();
    if (!syncId.isEmpty() && syncId != m_v2SyncId) {
        if (act == QLatin1String("upload_batch") && !m_v2OpenSyncIds.contains(syncId)) m_session->sendSyncV2Release(syncId, 3);
        return;
    }
    noteV2Answer();

    if (act == QLatin1String("transfer_status")) {
        const int status = data.value("status").toVariant().toInt();
        if (status == 3) {
            const bool confirmWaitRunning = m_timeout.isActive() && (m_wait == Wait::FirstConfirm || m_wait == Wait::Confirm);
            if (!confirmWaitRunning && !m_v2InFlightDownload) armTimeout(m_v2Phase == V2Phase::Conversation ? Wait::FirstConfirm : Wait::Confirm);
            setState(WaitingConfirm,
                     L("Đã gửi yêu cầu. Mở Zalo trên điện thoại và bấm Đồng ý để chuyển tin nhắn.",
                       "Request sent. Open Zalo on your phone and tap Allow to transfer messages."),
                     10);
        } else if (status == 1 || status == 4 || status == 5) {
            if (m_v2Phase == V2Phase::Message) releaseV2ConversationSession();
            setState(PhonePreparing,
                     L("Điện thoại đã đồng ý. Đang chờ điện thoại đóng gói và gửi tin nhắn...",
                       "The phone agreed. Waiting for it to pack and send messages..."),
                     20);
            const bool drained = !m_v2InFlightDownload && m_v2DownloadQueue.isEmpty() && !m_v2Importing;
            if (drained) armTimeout(v2StatusWait(status, v2BatchSeen(int(m_v2SeenBatchIdxs.size()), int(m_v2SeenUrls.size()))));
            else if (!m_v2HasSession && !m_v2InFlightDownload && !m_v2DownloadQueue.isEmpty()) armSessionInfoWait(false);
        } else if (status == 6 || status == 7) {
            releaseV2Sessions(0);
            m_v2Active = false;
            fail(L("Yêu cầu đồng bộ đã bị từ chối trên điện thoại.", "The sync request was declined on the phone."));
        } else if (status == 8) {
            releaseV2Sessions(2);
            m_v2Active = false;
            fail(L("Điện thoại đang khôi phục dữ liệu nên chưa thể gửi tin nhắn. Hãy thử lại sau.",
                   "The phone is restoring data and can't send messages now. Try again later."));
        } else if (status == 2) {
            setState(PhonePreparing,
                     L("Hãy mở Zalo trên điện thoại và giữ màn hình sáng để tiếp tục sao lưu.",
                       "Keep Zalo open on your phone so the backup can continue."),
                     20);
            if (!m_v2WakeUpSent) {
                m_v2WakeUpSent = true;
                m_session->sendSyncV2WakeUp(m_v2SyncId);
            }
            if (!m_v2Importing) armTimeout(v2StatusWait(status, v2BatchSeen(int(m_v2SeenBatchIdxs.size()), int(m_v2SeenUrls.size()))));
        } else if (status == 9 || status == 10) {
            releaseV2Sessions(2);
            m_v2Active = false;
            fail(L("Điện thoại đã hủy hoặc gặp lỗi khi đồng bộ.",
                   "The phone cancelled the sync or ran into an error."));
        }
        return;
    }

    const int batchType = data.value("batchType").toVariant().toInt();
    bool idxOk = false;
    const int idxParsed = data.value("idx").toVariant().toInt(&idxOk);
    const int batchIdx = (data.contains("idx") && idxOk && idxParsed >= 0) ? idxParsed : -1;
    const bool isLast = data.value("isLast").toVariant().toInt() == 1 || data.value("isLast").toBool();
    const bool transferError = act == QLatin1String("transfer_error");
    const int batchErr = transferError
        ? (data.contains("errorCode") ? data.value("errorCode").toVariant().toInt() : data.value("err").toVariant().toInt())
        : data.value("err").toVariant().toInt();
    if (transferError || (act == QLatin1String("upload_batch") && batchErr != 0)) {
        Network::ErrorCatalog::trace("phone-sync", QStringLiteral("v2 %1 code=%2 name=%3 type=%4 idx=%5 last=%6")
                                                       .arg(act).arg(batchErr).arg(Network::ErrorCatalog::phoneSyncName(batchErr))
                                                       .arg(batchType).arg(batchIdx).arg(isLast));
        if (batchType == 1) {
            if (batchIdx >= 0) m_v2SeenBatchIdxs.insert(batchIdx);
            if (isLast) {
                m_v2SawLastBatch = true;
                if (batchIdx >= 0) m_v2ExpectedBatches = batchIdx + 1;
            }
            if (batchErr != kV2EmptyPartitionErr) m_v2SessionPartial = true;
            processNextV2Download();
            return;
        }
        releaseV2Sessions(2);
        m_v2Active = false;
        if (transferError) {
            fail(Network::ErrorCatalog::pick(Network::ErrorCatalog::phoneSyncError(batchErr), m_lang == QLatin1String("en")));
        } else {
            fail(L("Điện thoại gặp lỗi khi gửi tin nhắn. Vui lòng thử lại.",
                   "The phone ran into an error while sending messages. Please try again."));
        }
        return;
    }

    if (act == QLatin1String("upload_batch")) {
        const QString msgUrl = data.value("msgUrl").toString(data.value("url").toString());
        log(QStringLiteral("v2 batch idx=%1 last=%2 type=%3 url=%4 seen=%5")
                .arg(batchIdx).arg(isLast).arg(batchType).arg(!msgUrl.isEmpty()).arg(m_v2SeenBatchIdxs.size()));
        if (batchIdx >= 0) m_v2SeenBatchIdxs.insert(batchIdx);
        if (isLast) {
            m_v2SawLastBatch = true;
            if (batchIdx >= 0) m_v2ExpectedBatches = batchIdx + 1;
        }
        if (msgUrl.isEmpty()) {
            if (isLast) maybeFinishV2();
            return;
        }
        const QString seenKey = QStringLiteral("%1:%2").arg(batchType).arg(msgUrl);
        if (m_v2SeenUrls.contains(seenKey)) {
            if (isLast) maybeFinishV2();
            return;
        }
        m_v2SeenUrls.insert(seenKey);

        if (batchType == 2) m_v2DownloadQueue.prepend({batchType, msgUrl});
        else m_v2DownloadQueue.append({batchType, msgUrl});
        if (batchType != 2 && !m_v2HasSession) extendSessionInfoWait();
        processNextV2Download();
    }
}

    struct V2MessageParseResult {
        enum ErrorKind { None, ReadFailed, InvalidFraming, DecryptFailed, ZstdFailed, ParseFailed };
        ErrorKind errorKind{None};
        V2::CryptoStatus cryptoStatus{V2::CryptoStatus::Ok};
        QVector<MobileHistorySync::BackupConversation> conversations;
        QVector<V2::ParsedSyncV2Conversation> metaConversations;
    };

    QString stripV2PartitionPrefix(QString id) {
        if (id.startsWith(QLatin1String("oneone/"))) return id.mid(7);
        if (id.startsWith(QLatin1String("group/"))) return id.mid(6);
        return id;
    }

    bool inflateV2Payload(const QByteArray& payload, QByteArray* proto) {
        if (payload.size() >= 4 &&
            static_cast<unsigned char>(payload.at(0)) == 0x28 &&
            static_cast<unsigned char>(payload.at(1)) == 0xb5 &&
            static_cast<unsigned char>(payload.at(2)) == 0x2f &&
            static_cast<unsigned char>(payload.at(3)) == 0xfd) {
            QByteArray zstdErr;
            return V2::zstdDecompress(payload, proto, &zstdErr) == V2::ZstdStatus::Ok;
        }
        *proto = payload;
        return true;
    }

    MobileHistorySync::BackupConversation backupConversationOf(const QString& partitionId) {
        MobileHistorySync::BackupConversation conv;
        conv.isGroup = partitionId.startsWith(QLatin1String("group/"));
        conv.plainId = stripV2PartitionPrefix(partitionId);
        return conv;
    }

    MobileHistorySync::BackupRow backupRowOf(const V2::ParsedSyncV2Message& pm, const QString& myNoisedUid) {
        MobileHistorySync::BackupRow row;
        row.globalMsgId = pm.globalId;
        row.cliMsgId = QString::number(pm.clientId);
        row.msgType = pm.msgType;
        row.ts = static_cast<qint64>(pm.timestamp);
        row.ttl = static_cast<qint64>(pm.ttl);
        const QString sender = stripV2PartitionPrefix(pm.senderId);
        if (!myNoisedUid.isEmpty() && sender == myNoisedUid) {
            row.senderId = QStringLiteral("0");
        } else {
            row.senderId = sender;
        }
        row.text = pm.content;
        for (const V2::ParsedSyncV2Attach& pa : pm.attaches) {
            decltype(row.parsedBin.attachs)::value_type ba;
            ba.type = pa.attachType.toUtf8().toStdString();
            ba.action = pa.action.toUtf8().toStdString();
            ba.params = pa.params.toUtf8().toStdString();
            ba.title = pa.title.toUtf8().toStdString();
            ba.href = pa.href.toUtf8().toStdString();
            ba.thumb = pa.thumb.toUtf8().toStdString();
            ba.description = pa.description.toUtf8().toStdString();
            ba.catId = pa.catId;
            ba.id = pa.id;
            row.parsedBin.attachs.push_back(std::move(ba));
        }
        if (pm.quote.has_value()) {
            V2::ParsedSyncV2Quote q = *pm.quote;
            q.ownerId = stripV2PartitionPrefix(q.ownerId);
            row.v2Quote = std::move(q);
        }
        if (!pm.mentions.isEmpty()) {
            row.v2Mentions.reserve(pm.mentions.size());
            for (const V2::ParsedSyncV2Mention& pmMention : pm.mentions) {
                V2::ParsedSyncV2Mention m = pmMention;
                m.uid = stripV2PartitionPrefix(m.uid);
                row.v2Mentions.append(std::move(m));
            }
        }
        return row;
    }

    void decodeV2PlaintextChunk(const QByteArray& compressed, bool tryConversationChunk, const QString& myNoisedUid,
                                V2MessageParseResult* out) {
        QByteArray proto;
        if (!inflateV2Payload(compressed, &proto)) {
            out->errorKind = V2MessageParseResult::ZstdFailed;
            return;
        }
        if (tryConversationChunk) {
            QVector<V2::ParsedSyncV2Conversation> convs;
            if (V2::parseSyncV2ConversationChunk(proto, &convs) && !convs.isEmpty()) {
                out->metaConversations.append(std::move(convs));
                return;
            }
        }
        QVector<V2::ParsedSyncV2Partition> parts;
        if (!V2::parseSyncV2Chunk(proto, &parts)) {
            out->errorKind = V2MessageParseResult::ParseFailed;
            return;
        }
        for (const V2::ParsedSyncV2Partition& part : parts) {
            MobileHistorySync::BackupConversation conv = backupConversationOf(part.id);
            if (conv.plainId.isEmpty()) continue;
            conv.rows.reserve(part.messages.size());
            for (const V2::ParsedSyncV2Message& pm : part.messages) conv.rows.append(backupRowOf(pm, myNoisedUid));
            if (!conv.rows.isEmpty()) out->conversations.append(std::move(conv));
        }
    }

    class V2BatchStream {
    public:
        V2BatchStream(const QString& path, const V2::SessionRecord& session, const QString& ownGlobalId,
                      bool conversationPhase)
            : m_path(path), m_file(path), m_session(session), m_ownGlobalId(ownGlobalId),
              m_conversationPhase(conversationPhase) {}
        ~V2BatchStream() {
            if (m_file.isOpen()) m_file.close();
            QFile::remove(m_path);
        }
        V2BatchStream(const V2BatchStream&) = delete;
        V2BatchStream& operator=(const V2BatchStream&) = delete;

        V2MessageParseResult::ErrorKind error() const { return m_error; }
        V2::CryptoStatus cryptoStatus() const { return m_cryptoStatus; }
        int partitionsSeen() const { return m_partitionsSeen; }
        int chunkFirstPartition() const { return m_chunkFirstPartition; }
        bool reject(V2MessageParseResult::ErrorKind kind) {
            m_error = kind;
            return false;
        }

        bool ensureOpen() {
            if (!QFile::exists(m_path)) return false;
            if (m_file.isOpen()) return true;
            return m_file.open(QIODevice::ReadOnly);
        }

        bool indexFrames() {
            if (!ensureOpen() || m_file.size() <= 0) return reject(V2MessageParseResult::ReadFailed);
            const qint64 size = m_file.size();
            qint64 pos = 0;
            while (pos < size) {
                if (size - pos < 4 || m_frames.size() >= kMaxV2FramesPerBatch) {
                    return reject(V2MessageParseResult::InvalidFraming);
                }
                uchar prefix[4];
                if (!m_file.seek(pos) || m_file.read(reinterpret_cast<char*>(prefix), 4) != 4) {
                    return reject(V2MessageParseResult::ReadFailed);
                }
                const qint64 length = qFromLittleEndian<quint32>(prefix);
                pos += 4;
                if (size - pos < length) return reject(V2MessageParseResult::InvalidFraming);
                m_frames.append(qMakePair(pos, length));
                pos += length;
            }
            return true;
        }

        void rewind() {
            m_partitions.clear();
            m_proto = QByteArray();
            m_frame = 0;
            m_partition = 0;
            m_message = 0;
            m_partitionOrdinal = -1;
            m_partitionsSeen = 0;
            m_chunkFirstPartition = 0;
        }

        bool scanAll(QSet<QString>* ids, QVector<V2::ParsedSyncV2Conversation>* meta, qsizetype* rowsOut,
                     int* partitionsOut) {
            auto want = [ids, this](const QString& rawId) {
                const QString id = stripV2PartitionPrefix(rawId);
                if (id.isEmpty() || id == QLatin1String("0") || id == QLatin1String("-1") || id == m_ownGlobalId) {
                    return;
                }
                ids->insert(id);
            };
            qsizetype rows = 0;
            int partitions = 0;
            while (m_error == V2MessageParseResult::None) {
                if (!loadFrame(meta)) break;
                for (const V2::SyncV2PartitionView& part : std::as_const(m_partitions)) {
                    const QString plainId = stripV2PartitionPrefix(part.id);
                    if (plainId.isEmpty()) continue;
                    qsizetype partRows = 0;
                    for (const QByteArrayView msgBytes : part.messages) {
                        const bool ok = V2::visitProto(msgBytes, [&want](const V2::ProtoField& f) {
                            if (f.wireType != 2) return true;
                            if (f.number == 1) {
                                want(QString::fromUtf8(f.bytes.data(), f.bytes.size()));
                            } else if (f.number == 8) {
                                V2::visitProto(f.bytes, [&want](const V2::ProtoField& mf) {
                                    if (mf.wireType != 2) return true;
                                    if (mf.number == 2) {
                                        V2::visitProto(mf.bytes, [&want](const V2::ProtoField& mn) {
                                            if (mn.wireType == 2 && mn.number == 1) {
                                                want(QString::fromUtf8(mn.bytes.data(), mn.bytes.size()));
                                            }
                                            return true;
                                        });
                                    } else if (mf.number == 4) {
                                        V2::visitProto(mf.bytes, [&want](const V2::ProtoField& qf) {
                                            if (qf.wireType == 2 && qf.number == 2) {
                                                want(QString::fromUtf8(qf.bytes.data(), qf.bytes.size()));
                                            }
                                            return true;
                                        });
                                    }
                                    return true;
                                });
                            }
                            return true;
                        });
                        if (!ok) continue;
                        ++partRows;
                        ++rows;
                        if (rows > kMaxV2RowsPerBatch) {
                            return reject(V2MessageParseResult::ParseFailed);
                        }
                    }
                    if (partRows > 0) {
                        ++partitions;
                        want(plainId);
                    }
                }
            }
            if (rowsOut) *rowsOut = rows;
            if (partitionsOut) *partitionsOut = partitions;
            return m_error == V2MessageParseResult::None;
        }

        QVector<MobileHistorySync::BackupConversation> next(int maxRows,
                                                            QVector<V2::ParsedSyncV2Conversation>* meta) {
            QVector<MobileHistorySync::BackupConversation> out;
            int rows = 0;
            while (rows < maxRows && m_error == V2MessageParseResult::None) {
                if (m_partition >= m_partitions.size()) {
                    if (!loadFrame(meta)) break;
                    continue;
                }
                const V2::SyncV2PartitionView& part = m_partitions.at(m_partition);
                MobileHistorySync::BackupConversation conv = backupConversationOf(part.id);
                const bool usable = !conv.plainId.isEmpty();
                while (usable && rows < maxRows && m_message < part.messages.size()) {
                    if (const auto pm = V2::parseSyncV2Message(part.messages.at(m_message++))) {
                        conv.rows.append(backupRowOf(*pm, m_ownGlobalId));
                        ++rows;
                    }
                }
                if (!conv.rows.isEmpty()) {
                    if (m_partitionOrdinal < 0) m_partitionOrdinal = m_partitionsSeen++;
                    if (out.isEmpty()) m_chunkFirstPartition = m_partitionOrdinal;
                    out.append(std::move(conv));
                }
                if (!usable || m_message >= part.messages.size()) {
                    ++m_partition;
                    m_message = 0;
                    m_partitionOrdinal = -1;
                }
            }
            if (m_error != V2MessageParseResult::None) return {};
            return out;
        }

    private:
        bool loadFrame(QVector<V2::ParsedSyncV2Conversation>* meta) {
            if (m_frame >= m_frames.size()) return false;
            m_partitions.clear();
            m_proto = QByteArray();
            m_partition = 0;
            m_message = 0;
            const auto [offset, length] = m_frames.at(m_frame++);
            QByteArray payload;
            if (!ensureOpen() || !m_file.seek(offset)) {
                return reject(V2MessageParseResult::ReadFailed);
            }
            const QByteArray sealed = m_file.read(length);
            if (sealed.size() != length) return reject(V2MessageParseResult::ReadFailed);
            m_cryptoStatus = V2::openMessage(m_session, sealed, &payload);
            if (m_cryptoStatus != V2::CryptoStatus::Ok) return reject(V2MessageParseResult::DecryptFailed);
            if (!inflateV2Payload(payload, &m_proto)) return reject(V2MessageParseResult::ZstdFailed);
            if (m_conversationPhase) {
                QVector<V2::ParsedSyncV2Conversation> convs;
                if (V2::parseSyncV2ConversationChunk(m_proto, &convs) && !convs.isEmpty()) {
                    if (meta) meta->append(convs);
                    return true;
                }
            }
            if (!V2::splitSyncV2Chunk(m_proto, &m_partitions)) return reject(V2MessageParseResult::ParseFailed);
            return true;
        }

        const QString m_path;
        QFile m_file;
        const V2::SessionRecord m_session;
        const QString m_ownGlobalId;
        const bool m_conversationPhase;
        V2MessageParseResult::ErrorKind m_error{V2MessageParseResult::None};
        V2::CryptoStatus m_cryptoStatus{V2::CryptoStatus::Ok};
        QVector<QPair<qint64, qint64>> m_frames;
        QByteArray m_proto;
        QVector<V2::SyncV2PartitionView> m_partitions;
        qsizetype m_frame{0};
        qsizetype m_partition{0};
        qsizetype m_message{0};
        int m_partitionOrdinal{-1};
        int m_partitionsSeen{0};
        int m_chunkFirstPartition{0};
    };

    struct V2BatchScan {
        QSet<QString> ids;
        QVector<V2::ParsedSyncV2Conversation> metaConversations;
        qsizetype rows{0};
        int partitions{0};
    };

    V2BatchScan scanV2Batch(V2BatchStream& stream, const QString& ownGlobalId) {
        Q_UNUSED(ownGlobalId);
        V2BatchScan scan;
        if (!stream.indexFrames()) return scan;
        stream.scanAll(&scan.ids, &scan.metaConversations, &scan.rows, &scan.partitions);
        stream.rewind();
        return scan;
    }

    V2MessageParseResult parseV2MetadataBatch(const QByteArray& bytes, const V2::KeyPair& ik, const V2::KeyPair& ek,
                                              bool conversationPhase, const QString& ownGlobalId,
                                              V2::SessionRecord* session, bool* hasSession) {
        V2MessageParseResult out;
        QVector<QByteArrayView> frames;
        if (!V2::splitFrames(bytes, &frames) || frames.isEmpty()) {
            out.errorKind = V2MessageParseResult::InvalidFraming;
            return out;
        }
        for (const QByteArrayView frame : frames) {
            V2::MetadataPlain metaOut;
            const V2::CryptoStatus st = V2::openMetadata(frame, ik.pub, ik.priv, ek.priv, &metaOut);
            if (st != V2::CryptoStatus::Ok) {
                out.errorKind = V2MessageParseResult::DecryptFailed;
                out.cryptoStatus = st;
                return out;
            }
            *session = metaOut.session;
            *hasSession = true;
            if (metaOut.plaintext.isEmpty()) continue;
            V2MessageParseResult metaRes;
            decodeV2PlaintextChunk(metaOut.plaintext, conversationPhase, ownGlobalId, &metaRes);
            if (metaRes.errorKind != V2MessageParseResult::None) continue;
            for (const auto& mc : std::as_const(metaRes.metaConversations)) out.metaConversations.append(mc);
            for (auto& conv : metaRes.conversations) out.conversations.append(std::move(conv));
        }
        return out;
    }

QStringList MobileHistorySync::v2IdsToResolve(const QVector<BackupConversation>& convs,
                                              const QHash<QString, QString>& known, const QSet<QString>& unresolved,
                                              const QString& ownGlobalId) {
    QSet<QString> ids;
    auto want = [&](const QString& id) {
        if (id.isEmpty() || id == QLatin1String("0") || id == QLatin1String("-1") || id == ownGlobalId) return;
        if (known.contains(id) || unresolved.contains(id)) return;
        ids.insert(id);
    };
    for (const auto& conv : convs) {
        want(conv.plainId);
        for (const auto& row : conv.rows) {
            want(row.senderId);
            if (row.v2Quote.has_value()) want(row.v2Quote->ownerId);
            for (const auto& m : row.v2Mentions) want(m.uid);
        }
    }
    return QStringList(ids.cbegin(), ids.cend());
}

MobileHistorySync::Wait MobileHistorySync::drainedQueueWait(bool v2Active, bool fulfilled, bool startedNextSession,
                                                          bool seenAnyBatch) {
    if (!v2Active || fulfilled || startedNextSession) return Wait::None;
    return seenAnyBatch ? Wait::BatchIdle : Wait::PhoneBackup;
}

bool MobileHistorySync::spoolV2Batch(const QString& path, const QByteArray& bytes) {
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) return false;
    f.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner);
    const bool ok = f.write(bytes) == bytes.size() && f.flush();
    f.close();
    if (!ok) QFile::remove(path);
    return ok;
}

bool MobileHistorySync::v2SessionDrained(bool queueEmpty, bool downloading, int spooled, bool parsing, bool importing) {
    return queueEmpty && !downloading && spooled == 0 && !parsing && !importing;
}

QString MobileHistorySync::v2PartitionOf(const V2::ParsedSyncV2Conversation& conv) {
    return (conv.convType == 2 ? QStringLiteral("group/") : QStringLiteral("oneone/")) + conv.convId;
}

bool MobileHistorySync::v2QueryRange(quint64 phoneLastTs, qint64 checkpoint, qint64* from, qint64* to) {
    const bool known = phoneLastTs > 0;
    if (known && checkpoint > 0 && quint64(checkpoint) >= phoneLastTs) return false;
    constexpr qint64 kOverlapMs = 60 * 1000;
    if (from) *from = known && checkpoint > 0 ? qMax<qint64>(0, checkpoint - kOverlapMs) : 0;
    if (to) *to = known ? qint64(phoneLastTs) : qint64(9007199254740991LL);
    return true;
}

QVector<V2::ParsedSyncV2Conversation> MobileHistorySync::v2ConversationsToFetch(
    const QVector<V2::ParsedSyncV2Conversation>& convs, const QHash<QString, qint64>& checkpoints,
    int* upToDate) {
    QVector<V2::ParsedSyncV2Conversation> out;
    out.reserve(convs.size());
    int skipped = 0;
    for (const auto& conv : convs) {
        if (v2QueryRange(conv.lastTs, checkpoints.value(v2PartitionOf(conv)), nullptr, nullptr)) out.append(conv);
        else ++skipped;
    }
    if (upToDate) *upToDate = skipped;
    std::stable_sort(out.begin(), out.end(), [](const auto& a, const auto& b) { return a.lastTs > b.lastTs; });
    return out;
}

QHash<QString, qint64> MobileHistorySync::v2SessionCheckpoints(const QVector<V2::ParsedSyncV2Conversation>& convs,
                                                               int begin, int end, bool partial,
                                                               const QSet<QString>& unresolved, int storeFailures) {
    QHash<QString, qint64> out;
    if (partial || storeFailures > 0) return out;
    for (int i = qMax(0, begin); i < qMin(int(convs.size()), end); ++i) {
        const auto& conv = convs.at(i);
        if (conv.lastTs > 0 && !unresolved.contains(conv.convId)) out.insert(v2PartitionOf(conv), qint64(conv.lastTs));
    }
    return out;
}

MobileHistorySync::Wait MobileHistorySync::v2StatusWait(int status, bool seenAnyBatch) {
    if (status == 2) return Wait::PhoneBackup;
    return seenAnyBatch ? Wait::BatchIdle : Wait::FirstBatch;
}

bool MobileHistorySync::v2BatchSeen(int indexedBatches, int batchUrls) {
    return indexedBatches > 0 || batchUrls > 0;
}

int MobileHistorySync::v2AckTimeoutMs() {
    return 10 * 1000;
}

void MobileHistorySync::onV2RequestAcked(int err) {
    if (!m_v2Active || !m_v2AwaitingAck) return;
    m_v2AwaitingAck = false;
    log(QStringLiteral("v2 590 ack err=%1").arg(err));
    if (err != 0) {
        endV2OnStall(L("Máy chủ Zalo từ chối yêu cầu đồng bộ. Hãy thử lại sau.",
                       "Zalo's server refused the sync request. Try again later."));
    }
}

bool MobileHistorySync::v2CanRetrySession(int retries) {
    return retries < kMaxSessionRetries;
}

bool MobileHistorySync::v2PreferIncremental(const QString& syncedMarker, const QString& failedMarker) {
    return syncedMarker == QLatin1String("1") && failedMarker != QLatin1String("1");
}

bool MobileHistorySync::v2IncrementalUnsupported(bool conversationListReceived) {
    return !conversationListReceived;
}

bool MobileHistorySync::v2StallEndsPartially(int conversationsDone) {
    return conversationsDone > 0;
}

QString MobileHistorySync::v2PartialStatus(bool english, int conversationsDone, int conversationsTotal) {
    return (english ? QStringLiteral("The phone stopped answering after %1 of %2 conversations. Sync again to continue.")
                    : QStringLiteral("Điện thoại ngừng phản hồi sau %1/%2 hội thoại. Bấm Đồng bộ lại để lấy tiếp."))
        .arg(conversationsDone)
        .arg(conversationsTotal);
}

QString MobileHistorySync::v2UnfinishedStatus(bool english, int conversations) {
    if (conversations <= 0) {
        return english ? QStringLiteral("Some conversations may be missing. Sync again to get the rest.")
                       : QStringLiteral("Có thể còn thiếu một số hội thoại. Bấm Đồng bộ lại để lấy tiếp.");
    }
    return (english ? QStringLiteral("Up to %1 conversations may be missing messages. Sync again to get the rest.")
                    : QStringLiteral("Có thể còn thiếu tin nhắn ở tối đa %1 hội thoại. Bấm Đồng bộ lại để lấy tiếp."))
        .arg(conversations);
}

void MobileHistorySync::endV2OnStall(const QString& failure) {
    if (m_v2Phase != V2Phase::Message || !v2StallEndsPartially(m_v2SessionStart)) {
        fail(failure);
        return;
    }
    log(QStringLiteral("v2 stopped early: no answer, conversations done=%1 of %2")
            .arg(m_v2SessionStart).arg(m_v2PendingConvs.size()));
    m_timeout.stop();
    m_stopNote = v2PartialStatus(m_lang == "en", m_v2SessionStart, int(m_v2PendingConvs.size()));
    releaseV2Sessions(1);
    m_v2Active = false;
    m_v2Stream.reset();
    m_conversations.clear();
    finishImport();
}

int MobileHistorySync::v2MessageSessionProgress(int conversationsDone, int conversationsTotal) {
    if (conversationsTotal <= 0) return 30;
    return 30 + (68 * qBound(0, conversationsDone, conversationsTotal)) / conversationsTotal;
}

int MobileHistorySync::v2DownloadProgress(bool v2Active, int batchType, int lastProgress) {
    if (v2Active) return lastProgress;
    return batchType == 2 ? 30 : 50;
}

bool MobileHistorySync::v2SessionFulfilled(bool sawLastBatch, int expectedBatches, int seenBatches) {
    return sawLastBatch && (expectedBatches < 0 || seenBatches >= expectedBatches);
}

void MobileHistorySync::processNextV2Download() {
    if (!m_v2Active || !m_session || m_v2InFlightDownload || m_v2MetaDecoding) return;
    if (m_v2DownloadQueue.isEmpty()) {
        if (!v2SessionDrained(true, false, int(m_v2Spooled.size()), m_v2Parsing, m_v2Importing)) return;
        const quint64 generationBefore = m_generation;
        maybeFinishV2();
        const Wait wait = drainedQueueWait(
            m_v2Active, v2SessionFulfilled(m_v2SawLastBatch, m_v2ExpectedBatches, int(m_v2SeenBatchIdxs.size())),
            m_generation != generationBefore, v2BatchSeen(int(m_v2SeenBatchIdxs.size()), int(m_v2SeenUrls.size())));
        if (wait != Wait::None) armTimeout(wait);
        return;
    }
    const int next = nextV2DownloadIndex();
    if (next < 0) {
        armSessionInfoWait(true);
        return;
    }
    startV2Download(m_v2DownloadQueue.takeAt(next));
}

int MobileHistorySync::nextV2DownloadIndex() const {
    for (int i = 0; i < m_v2DownloadQueue.size(); ++i) {
        if (m_v2HasSession || m_v2DownloadQueue.at(i).batchType == 2) return i;
    }
    return -1;
}

std::shared_ptr<QFile> MobileHistorySync::openV2Spool() {
    auto spool = std::make_shared<QFile>(QDir(v2WorkDir()).filePath(QStringLiteral("v2-%1.bin").arg(++m_v2SpoolSeq)));
    if (!spool->open(QIODevice::WriteOnly | QIODevice::Truncate)) return {};
    spool->setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner);
    return spool;
}

void MobileHistorySync::failV2Download(const QString& reason) {
    m_v2InFlightDownload = false;
    releaseV2Sessions(2);
    m_v2Active = false;
    fail(reason);
}

void MobileHistorySync::failV2TooLarge() {
    failV2Download(L("Dữ liệu điện thoại gửi quá lớn (trên 64 MB) nên chưa nhận được.",
                     "The data sent by the phone is too large (over 64 MB) to receive."));
}

void MobileHistorySync::failV2Storage() {
    failV2Download(L("Không lưu tạm được tin nhắn điện thoại gửi. Hãy kiểm tra dung lượng trống rồi thử lại.",
                     "Couldn't save the messages sent by the phone. Check free disk space and try again."));
}

void MobileHistorySync::startV2Download(const V2BatchTask& task) {
    m_v2InFlightDownload = true;
    setState(PhonePreparing,
             task.batchType == 2
                 ? L("Đang nhận thông tin đồng bộ từ điện thoại...", "Receiving sync details from the phone...")
                 : L("Đang nhận tin nhắn từ điện thoại...", "Receiving messages from the phone..."),
             v2DownloadProgress(m_v2Active, task.batchType, m_lastProgress));
    armTimeout(Wait::Download);

    QNetworkReply* reply = m_session->getWithCookies(QUrl(task.url));
    if (!reply) {
        fail(L("Không tải được dữ liệu từ điện thoại.", "Couldn't download the data from the phone."));
        return;
    }
    const auto download = std::make_shared<V2Download>();
    download->task = task;
    download->generation = m_generation;
    if (task.batchType == 1 && m_v2HasSession) download->spool = openV2Spool();
    reply->setReadBufferSize(download->spool ? kV2StreamChunkBytes : kMaxV2BatchBytes + 1);
    m_download = reply;
    if (download->spool) {
        connect(reply, &QNetworkReply::readyRead, this, [reply, download]() {
            const QByteArray chunk = reply->readAll();
            if (download->spoolFailed || chunk.isEmpty()) return;
            if (download->spool->write(chunk) != chunk.size()) {
                download->spoolFailed = true;
                reply->abort();
            }
        });
    }
    connect(reply, &QNetworkReply::downloadProgress, this, [this, reply, download](qint64 got, qint64 total) {
        if (download->generation != m_generation || !m_v2Active) return;
        armTimeout(Wait::Download);
        if (got > kMaxV2BatchBytes || total > kMaxV2BatchBytes) {
            download->tooLarge = true;
            reply->abort();
        }
    });
    connect(reply, &QNetworkReply::finished, this, [this, reply, download]() {
        reply->deleteLater();
        if (m_download == reply) m_download.clear();
        if (QFile* spool = download->spool.get()) {
            const QByteArray tail = reply->readAll();
            if (!download->spoolFailed && !tail.isEmpty() && spool->write(tail) != tail.size()) download->spoolFailed = true;
            if (!spool->flush() || spool->size() <= 0 || spool->size() > kMaxV2BatchBytes) download->spoolFailed = true;
            spool->close();
        }
        finishV2Download(reply, *download);
    });
}

void MobileHistorySync::finishV2Download(QNetworkReply* reply, const V2Download& download) {
    auto dropSpool = qScopeGuard([&download]() {
        if (download.spool) QFile::remove(download.spool->fileName());
    });
    if (download.generation != m_generation || !m_v2Active) return;
    if (download.tooLarge) {
        failV2TooLarge();
        return;
    }
    const int httpStatus = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (reply->error() != QNetworkReply::NoError || httpStatus >= 400) {
        const bool en = m_lang == QLatin1String("en");
        const QString detail = httpStatus > 0
            ? Network::ErrorCatalog::render(httpStatus, QStringLiteral("HTTP %1").arg(httpStatus), en)
            : Network::ErrorCatalog::render(0, reply->errorString(), en);
        failV2Download(L("Không nhận được tin nhắn từ điện thoại: ", "Couldn't receive messages from the phone: ") + detail);
        return;
    }
    if (download.spool) {
        if (download.spoolFailed) {
            failV2Storage();
            return;
        }
        dropSpool.dismiss();
        m_v2InFlightDownload = false;
        m_v2Spooled.append(download.spool->fileName());
        pumpV2();
        return;
    }
    const QByteArray bytes = reply->readAll();
    if (bytes.size() > kMaxV2BatchBytes || reply->header(QNetworkRequest::ContentLengthHeader).toLongLong() > kMaxV2BatchBytes) {
        failV2TooLarge();
        return;
    }
    if (download.task.batchType == 1) {
        keepV2Batch(bytes);
        return;
    }
    m_v2InFlightDownload = false;
    if (download.task.batchType == 2) startV2MetadataDecode(bytes);
    else pumpV2();
}

void MobileHistorySync::keepV2Batch(const QByteArray& bytes) {
    if (!m_v2HasSession) {
        failV2Download(L("Thiếu thông tin đồng bộ từ điện thoại. Vui lòng thử lại.", "Sync details from the phone are missing. Please try again."));
        return;
    }
    const quint64 gen = m_generation;
    const QString path = QDir(v2WorkDir()).filePath(QStringLiteral("v2-%1-%2.bin").arg(gen).arg(++m_v2SpoolSeq));
    const QPointer<MobileHistorySync> self(this);
    QThreadPool::globalInstance()->start([self, gen, path, bytes]() {
        const bool ok = spoolV2Batch(path, bytes);
        QMetaObject::invokeMethod(QCoreApplication::instance(), [self, gen, path, ok]() {
            if (!self || gen != self->m_generation || !self->m_v2Active) {
                if (ok) QFile::remove(path);
                return;
            }
            if (!ok) {
                self->failV2Storage();
                return;
            }
            self->m_v2Spooled.append(path);
            self->m_v2InFlightDownload = false;
            self->pumpV2();
        }, Qt::QueuedConnection);
    });
}

QString MobileHistorySync::v2WorkDir() {
    if (m_workDir.isEmpty()) {
        m_workDir = QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation))
                        .filePath(QStringLiteral("sync/%1").arg(QUuid::createUuid().toString(QUuid::Id128)));
        QDir().mkpath(m_workDir);
        QFile::setPermissions(m_workDir, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);
    }
    return m_workDir;
}

void MobileHistorySync::pumpV2() {
    if (!m_v2Active) return;
    if (!m_v2Importing && !m_v2Parsing && !m_v2MetaDecoding) {
        if (!m_v2Conversations.isEmpty()) importV2Batch();
        else if (!m_v2Spooled.isEmpty()) startV2Parse();
    }
    processNextV2Download();
}

void MobileHistorySync::startV2Parse() {
    const auto stream = std::make_shared<V2BatchStream>(m_v2Spooled.takeFirst(), m_v2Session, m_v2OwnGlobalId,
                                                        m_v2Phase == V2Phase::Conversation);
    m_v2Parsing = true;
    const quint64 gen = m_generation;
    const QString ownGlobalId = m_v2OwnGlobalId;
    const QPointer<MobileHistorySync> self(this);
    QThreadPool::globalInstance()->start([self, gen, stream, ownGlobalId]() {
        const Zalos::Core::ThreadHeapRelease heapRelease;
        auto scan = std::make_shared<V2BatchScan>(scanV2Batch(*stream, ownGlobalId));
        QMetaObject::invokeMethod(QCoreApplication::instance(), [self, gen, stream, scan]() {
            if (!self || gen != self->m_generation || !self->m_v2Active) return;
            self->m_v2Parsing = false;
            if (stream->error() != V2MessageParseResult::None) {
                self->failV2Stream(*stream);
                return;
            }
            self->appendV2Conversations(scan->metaConversations);
            if (scan->rows > 0) {
                self->m_v2Stream = stream;
                self->m_v2BatchPartitions = scan->partitions;
                self->m_v2ChunkFirstPartition = 0;
                self->m_v2Importing = true;
                self->m_conversations.clear();
                QStringList ids;
                for (const QString& id : std::as_const(scan->ids)) {
                    if (!self->m_ids.contains(id) && !self->m_v2UnresolvedIds.contains(id)) ids.append(id);
                }
                self->resolveV2Ids(ids, 0);
            }
            self->pumpV2();
        }, Qt::QueuedConnection);
    });
}

void MobileHistorySync::readNextV2Chunk() {
    const quint64 gen = m_generation;
    const auto stream = m_v2Stream;
    const QPointer<MobileHistorySync> self(this);
    QThreadPool::globalInstance()->start([self, gen, stream]() {
        const Zalos::Core::ThreadHeapRelease heapRelease;
        auto page = std::make_shared<QVector<BackupConversation>>(stream->next(kBackupPageRows, nullptr));
        QMetaObject::invokeMethod(QCoreApplication::instance(), [self, gen, stream, page]() {
            if (!self || gen != self->m_generation || !self->m_v2Active || self->m_v2Stream != stream) return;
            if (stream->error() != V2MessageParseResult::None) {
                self->failV2Stream(*stream);
                return;
            }
            if (page->isEmpty()) {
                self->m_v2Stream.reset();
                self->m_v2Importing = false;
                self->pumpV2();
                return;
            }
            self->m_conversations = std::move(*page);
            self->m_v2ChunkFirstPartition = stream->chunkFirstPartition();
            self->m_importIndex = 0;
            self->m_importRowOffset = 0;
            self->m_currentConvImported = false;
            self->noteV2RowsHeld();
            self->importNextChunk();
        }, Qt::QueuedConnection);
    });
}

void MobileHistorySync::failV2Stream(const V2BatchStream& stream) {
    QString err;
    switch (stream.error()) {
    case V2MessageParseResult::ReadFailed:
        err = L("Không đọc lại được tin nhắn đã lưu tạm. Vui lòng thử lại.",
                "Couldn't read back the saved messages. Please try again.");
        break;
    case V2MessageParseResult::InvalidFraming:
        err = L("Dữ liệu điện thoại gửi không hợp lệ. Vui lòng thử lại.", "The data sent by the phone is invalid. Please try again.");
        break;
    case V2MessageParseResult::DecryptFailed:
        Network::ErrorCatalog::trace("phone-sync", QStringLiteral("v2 message decrypt failed status=%1")
                                                       .arg(V2::cryptoStatusName(stream.cryptoStatus())));
        [[fallthrough]];
    case V2MessageParseResult::ZstdFailed:
    case V2MessageParseResult::ParseFailed:
    case V2MessageParseResult::None:
        err = L("Không đọc được tin nhắn điện thoại gửi. Vui lòng thử lại.",
                "Couldn't read the messages sent by the phone. Please try again.");
        break;
    }
    releaseV2Sessions(2);
    m_v2Active = false;
    fail(err);
}

void MobileHistorySync::appendV2Conversations(const QVector<V2::ParsedSyncV2Conversation>& convs) {
    for (const auto& mc : convs) {
        const QString key = QStringLiteral("%1:%2").arg(mc.convType).arg(mc.convId);
        if (!m_v2PendingConvKeys.contains(key)) {
            m_v2PendingConvKeys.insert(key);
            m_v2PendingConvs.append(mc);
        }
    }
}

void MobileHistorySync::noteV2RowsHeld() {
    qsizetype rows = 0;
    for (const auto& conv : std::as_const(m_conversations)) rows += conv.rows.size();
    for (const auto& conv : std::as_const(m_v2Conversations)) rows += conv.rows.size();
    m_v2PeakRows = qMax(m_v2PeakRows, rows);
}

void MobileHistorySync::startV2MetadataDecode(const QByteArray& bytes) {
    m_v2MetaDecoding = true;
    const quint64 gen = m_generation;
    const V2::KeyPair ik = m_v2Ik;
    const V2::KeyPair ek = m_v2Ek;
    const bool conversationPhase = m_v2Phase == V2Phase::Conversation;
    const QString ownGlobalId = m_v2OwnGlobalId;
    const QPointer<MobileHistorySync> self(this);
    QThreadPool::globalInstance()->start([self, gen, bytes, ik, ek, conversationPhase, ownGlobalId]() {
        const Zalos::Core::ThreadHeapRelease heapRelease;
        V2::SessionRecord session;
        bool hasSession = false;
        V2MessageParseResult res = parseV2MetadataBatch(bytes, ik, ek, conversationPhase, ownGlobalId, &session, &hasSession);
        QMetaObject::invokeMethod(QCoreApplication::instance(), [self, gen, res = std::move(res), session, hasSession]() mutable {
            if (!self || gen != self->m_generation) return;
            self->m_v2MetaDecoding = false;
            if (!self->m_v2Active) return;
            if (res.errorKind == V2MessageParseResult::InvalidFraming || res.errorKind == V2MessageParseResult::DecryptFailed) {
                QString err;
                if (res.errorKind == V2MessageParseResult::InvalidFraming) {
                    err = self->L("Dữ liệu điện thoại gửi không hợp lệ. Vui lòng thử lại.", "The data sent by the phone is invalid. Please try again.");
                } else {
                    Network::ErrorCatalog::trace("phone-sync", QStringLiteral("v2 metadata decrypt failed status=%1")
                                                                   .arg(V2::cryptoStatusName(res.cryptoStatus)));
                    err = self->L("Không đọc được thông tin đồng bộ từ điện thoại. Vui lòng thử lại.",
                                  "Couldn't read the sync details from the phone. Please try again.");
                }
                self->releaseV2Sessions(2);
                self->m_v2Active = false;
                self->fail(err);
                return;
            }
            if (hasSession) {
                self->m_v2Session = session;
                self->m_v2HasSession = true;
            }
            self->appendV2Conversations(res.metaConversations);
            for (auto& conv : res.conversations) {
                self->m_v2Conversations.append(std::move(conv));
            }
            self->pumpV2();
        }, Qt::QueuedConnection);
    });
}

void MobileHistorySync::maybeFinishV2() {
    if (!m_v2Active || !v2SessionDrained(m_v2DownloadQueue.isEmpty(), m_v2InFlightDownload, int(m_v2Spooled.size()),
                                         m_v2Parsing || m_v2MetaDecoding, m_v2Importing)
        || !m_v2SawLastBatch) {
        return;
    }
    if (!v2SessionFulfilled(m_v2SawLastBatch, m_v2ExpectedBatches, int(m_v2SeenBatchIdxs.size()))) {
        log(QStringLiteral("v2 waiting for batches: seen=%1 expected=%2")
                .arg(m_v2SeenBatchIdxs.size()).arg(m_v2ExpectedBatches));
        return;
    }
    m_timeout.stop();
    log(QStringLiteral("v2 session done ussidx=%1 retries=%2 import_ticks=%3 convert_ms=%4 save_ms=%5")
            .arg(m_v2UssIdx).arg(m_v2SessionRetries).arg(m_importTicks - m_sessionTicks0)
            .arg(m_importConvertMs - m_sessionConvert0).arg(m_importSaveMs - m_sessionSave0));
    m_sessionTicks0 = m_importTicks;
    m_sessionConvert0 = m_importConvertMs;
    m_sessionSave0 = m_importSaveMs;
    m_v2SessionRetries = 0;
    const int sessionStoreFailures = m_storeFailed - m_sessionFailed0;
    m_sessionFailed0 = m_storeFailed;
    if (m_v2SessionPartial) {
        ++m_v2PartialSessions;
        if (m_v2Phase == V2Phase::Message) m_v2UnfinishedConvs += m_v2ConvCursor - m_v2SessionStart;
        else m_v2ListPartial = true;
    }
    if (m_v2ListPartial && m_v2PendingConvs.isEmpty() && m_v2Phase == V2Phase::Conversation) {
        fail(L("Điện thoại chưa gửi được danh sách hội thoại. Hãy mở Zalo trên điện thoại rồi thử lại.",
               "The phone couldn't send its list of conversations. Open Zalo on your phone and try again."));
        return;
    }
    if (m_v2Phase == V2Phase::Message && m_saveCheckpoints) {
        const auto marks = v2SessionCheckpoints(m_v2PendingConvs, m_v2SessionStart, m_v2ConvCursor, m_v2SessionPartial,
                                                  m_v2UnresolvedIds, sessionStoreFailures);
        if (!marks.isEmpty()) m_saveCheckpoints(marks);
    }
    if (m_v2Phase == V2Phase::Conversation && !m_v2PendingConvs.isEmpty()) {
        m_v2Checkpoints = m_loadCheckpoints ? m_loadCheckpoints() : QHash<QString, qint64>{};
        int upToDate = 0;
        const int listed = int(m_v2PendingConvs.size());
        m_v2PendingConvs = v2ConversationsToFetch(m_v2PendingConvs, m_v2Checkpoints, &upToDate);
        log(QStringLiteral("v2 conversations: listed=%1 to_fetch=%2 up_to_date=%3")
                .arg(listed).arg(m_v2PendingConvs.size()).arg(upToDate));
        m_v2Phase = V2Phase::Message;
        m_v2ConvCursor = 0;
        if (!m_v2PendingConvs.isEmpty()) {
            sendNextV2MessageSession();
            return;
        }
    }
    if (m_v2Phase == V2Phase::Message && m_v2ConvCursor < m_v2PendingConvs.size()) {
        sendNextV2MessageSession();
        return;
    }
    releaseV2Sessions(1);
    m_v2Active = false;
    m_conversations.clear();
    log(QStringLiteral("v2 ids: resolved=%1 unresolved=%2 partial_sessions=%3")
            .arg(m_ids.size()).arg(m_v2UnresolvedIds.size()).arg(m_v2PartialSessions));
    if (m_v2ListPartial || m_v2UnfinishedConvs > 0) {
        m_stopNote = v2UnfinishedStatus(m_lang == QLatin1String("en"), m_v2ListPartial ? 0 : m_v2UnfinishedConvs);
    }
    finishImport();
}

void MobileHistorySync::importV2Batch() {
    if (!m_v2Active || m_v2Conversations.isEmpty()) return;
    m_v2Importing = true;
    m_conversations = std::move(m_v2Conversations);
    m_v2Conversations.clear();
    noteV2RowsHeld();
    resolveV2Ids(v2IdsToResolve(m_conversations, m_ids, m_v2UnresolvedIds, m_v2OwnGlobalId), 0);
}

void MobileHistorySync::resolveV2Ids(const QStringList& ids, int attempt) {
    constexpr int kDecryptBatch = 50;
    constexpr int kDecryptRetries = 2;
    if (ids.isEmpty()) {
        m_importIndex = 0;
        m_importRowOffset = 0;
        m_currentConvImported = false;
        setState(Importing, L("Đang nhập tin nhắn từ điện thoại...", "Importing messages from the phone..."), m_lastProgress);
        importNextChunk();
        return;
    }
    struct Pending {
        int outstanding{0};
        bool transportFailed{false};
    };
    auto pending = std::make_shared<Pending>();
    const quint64 gen = m_generation;
    for (int i = 0; i < ids.size(); i += kDecryptBatch) {
        const QStringList chunk = ids.mid(i, kDecryptBatch);
        pending->outstanding++;
        m_session->decryptGlobalIds(chunk, [this, pending, gen, ids, attempt](bool ok, const QJsonValue& data,
                                                                             const QString&, int) {
            if (gen != m_generation || !m_v2Active) return;
            if (ok) {
                const QHash<QString, QString> map = Network::ZaloSession::globalIdMapOf(data);
                for (auto it = map.constBegin(); it != map.constEnd(); ++it) m_ids.insert(it.key(), it.value());
            } else {
                pending->transportFailed = true;
            }
            if (--pending->outstanding > 0) return;
            QStringList missing;
            for (const QString& id : ids) {
                if (!m_ids.contains(id)) missing.append(id);
            }
            if (!missing.isEmpty() && attempt < kDecryptRetries) {
                QTimer::singleShot(300, this, [this, gen, missing, attempt]() {
                    if (gen == m_generation && m_v2Active) resolveV2Ids(missing, attempt + 1);
                });
                return;
            }
            if (pending->transportFailed) {
                fail(L("Không đối chiếu được danh bạ với máy chủ Zalo.", "Couldn't match contacts with Zalo's servers."));
                return;
            }
            for (const QString& id : std::as_const(missing)) m_v2UnresolvedIds.insert(id);
            resolveV2Ids({}, 0);
        });
    }
}

}

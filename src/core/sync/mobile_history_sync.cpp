#include "mobile_history_sync.h"
#include "mobile_history_sync_internal.h"

#include "network/error_catalog.h"
#include "network/zalo_session.h"
#include "sync/v2/sync_v2_fallback.h"

#include <utility>

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QNetworkReply>
#include <QStandardPaths>

namespace Zalos::Core::Sync {

using namespace Detail;

MobileHistorySync::MobileHistorySync(Network::ZaloSession* session, QObject* parent)
    : QObject(parent), m_session(session) {
    QDir(QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)).filePath(QStringLiteral("sync")))
        .removeRecursively();
    m_clock.start();
    m_timeout.setSingleShot(true);
    connect(&m_timeout, &QTimer::timeout, this, &MobileHistorySync::onTimeout);
    m_logFlushTimer.setSingleShot(true);
    m_logFlushTimer.setInterval(500);
    connect(&m_logFlushTimer, &QTimer::timeout, this, [this]() { flushLog(); });
}

MobileHistorySync::~MobileHistorySync() {
    cleanup();
    flushLog();
}

void MobileHistorySync::armTimeout(Wait wait) {
    const bool confirmWait = wait == Wait::FirstConfirm || wait == Wait::Confirm;
    if (m_v2Active && m_state == WaitingConfirm && !confirmWait && wait != Wait::Download && wait != Wait::Link) {
        if (m_timeout.isActive() && (m_wait == Wait::FirstConfirm || m_wait == Wait::Confirm)) return;
        wait = m_v2Phase == V2Phase::Conversation ? Wait::FirstConfirm : Wait::Confirm;
    }
    m_wait = wait;
    m_timeout.start(waitMs(wait));
}

void MobileHistorySync::armSessionInfoWait(bool keepPause) {
    if (m_timeout.isActive() && m_wait == Wait::SessionInfo) return;
    if (keepPause && m_timeout.isActive() && m_wait == Wait::PhoneBackup) return;
    armTimeout(Wait::SessionInfo);
    if (m_wait == Wait::SessionInfo) m_sessionInfoSince = m_clock.elapsed();
}

void MobileHistorySync::extendSessionInfoWait() {
    if (!m_timeout.isActive() || m_wait != Wait::SessionInfo) return;
    m_timeout.start(sessionInfoWaitMs(m_clock.elapsed() - m_sessionInfoSince));
}

int MobileHistorySync::sessionInfoWaitMs(qint64 elapsedMs) {
    return int(qBound(qint64(0), qint64(kSessionInfoMaxMs) - qMax(qint64(0), elapsedMs), qint64(kFirstBatchMs)));
}

int MobileHistorySync::waitMs(Wait wait) {
    switch (wait) {
    case Wait::FirstConfirm: return kFirstConfirmTimeoutMs;
    case Wait::Confirm: return kConfirmTimeoutMs;
    case Wait::PhoneBackup: return kBackupTimeoutMs;
    case Wait::Download: return kDownloadStallMs;
    case Wait::FirstBatch:
    case Wait::SessionInfo: return kFirstBatchMs;
    case Wait::BatchIdle: return kBatchIdleMs;
    case Wait::Link: return kLinkWaitMs;
    case Wait::None: break;
    }
    return 0;
}

MobileHistorySync::Wait MobileHistorySync::v2RequestWait(const QString& type) {
    return type == QLatin1String("conversation") ? Wait::FirstConfirm : Wait::Confirm;
}

int MobileHistorySync::confirmWaitAfterV2SignalMs(int elapsedMs) {
    return qMax(0, kConfirmTimeoutMs - qMax(0, elapsedMs));
}

void MobileHistorySync::onTimeout() {
    if (m_v2Active && (m_v2Importing || m_v2Parsing || m_v2MetaDecoding) && !m_v2InFlightDownload) return;
    if (m_v2Active && m_state != WaitingConfirm && !m_v2HasSession && !m_v2InFlightDownload
        && !m_v2DownloadQueue.isEmpty()) {
        onV2SessionInfoMissing();
        return;
    }
    const Wait expired = std::exchange(m_wait, Wait::None);
    const bool askingUser = m_state == WaitingConfirm && expired != Wait::Download && expired != Wait::FirstConfirm
        && expired != Wait::Link;
    const Wait wait = askingUser ? Wait::Confirm : expired;
    switch (wait) {
    case Wait::FirstBatch:
        if (m_v2Active && !v2BatchSeen(int(m_v2SeenBatchIdxs.size()), int(m_v2SeenUrls.size()))) {
            if (m_v2Phase == V2Phase::Message && v2CanRetrySession(m_v2SessionRetries)) {
                log(QStringLiteral("v2 session retry %1: no batch after the phone confirmed").arg(m_v2SessionRetries + 1));
                ++m_v2SessionRetries;
                m_v2ConvCursor = m_v2SessionStart;
                sendNextV2MessageSession();
            } else {
                endV2OnStall(L("Điện thoại không gửi tin nhắn dù đã đồng ý. Hãy mở Zalo trên điện thoại rồi thử lại.",
                               "The phone agreed but sent no messages. Open Zalo on your phone and try again."));
            }
            return;
        }
        break;
    case Wait::BatchIdle:
        if (m_v2Active && !m_v2InFlightDownload && m_v2DownloadQueue.isEmpty()) {
            log(QStringLiteral("v2 session idle: seen=%1 expected=%2 last=%3")
                    .arg(m_v2SeenBatchIdxs.size()).arg(m_v2ExpectedBatches).arg(m_v2SawLastBatch));
            m_v2SessionPartial = true;
            m_v2SawLastBatch = true;
            m_v2ExpectedBatches = -1;
            maybeFinishV2();
            return;
        }
        break;
    case Wait::PhoneBackup: {
        const QString reason = L("Điện thoại chưa gửi bản sao lưu sau 30 phút.", "The phone did not send a backup within 30 minutes.");
        if (m_v2Active) endV2OnStall(reason);
        else fail(reason);
        return;
    }
    case Wait::FirstConfirm:
    case Wait::Confirm:
        if (m_state == WaitingConfirm && !m_v2Active
            && V2::decideFallback(0, true, m_sawSyncV2) == V2::FallbackTrigger::ConfirmTimeoutAfterV2) {
            startV2Fallback(QStringLiteral("confirm timeout after transfer_sync2"));
            return;
        }
        if (m_state == WaitingConfirm) {
            fail(L("Điện thoại chưa xác nhận yêu cầu đồng bộ. Lưu ý: đồng bộ tin nhắn từ điện thoại (nhất là iPhone) vẫn đang thử nghiệm.",
                   "The phone did not confirm the sync request. Note: syncing messages from the phone (especially iPhone) is still experimental."));
            return;
        }
        if (m_v2Active && m_v2Phase == V2Phase::Message && v2CanRetrySession(m_v2SessionRetries)) {
            log(QStringLiteral("v2 session retry %1: no answer, waking the phone").arg(m_v2SessionRetries + 1));
            if (m_session) m_session->sendSyncV2WakeUp(m_v2SyncId);
            ++m_v2SessionRetries;
            m_v2ConvCursor = m_v2SessionStart;
            sendNextV2MessageSession();
            return;
        }
        if (m_v2Active) {
            endV2OnStall(L("Điện thoại không phản hồi yêu cầu đồng bộ sau %1 phút. Hãy mở Zalo trên điện thoại rồi thử lại.",
                           "The phone did not answer the sync request within %1 minutes. Open Zalo on your phone and try again.")
                             .arg(waitMs(wait) / 60000));
            return;
        }
        break;
    case Wait::Download:
        if (!m_v2Active) {
            fail(L("Tải bản sao lưu bị gián đoạn do mất kết nối mạng quá lâu.",
                   "Backup download timed out due to network inactivity."));
            return;
        }
        log(QStringLiteral("v2 batch download stalled: queued=%1").arg(m_v2DownloadQueue.size()));
        ++m_generation;
        m_v2InFlightDownload = false;
        m_v2DownloadQueue.clear();
        if (m_download) m_download->abort();
        endV2OnStall(L("Mạng bị gián đoạn quá lâu khi nhận tin nhắn từ điện thoại. Hãy kiểm tra kết nối rồi bấm Đồng bộ lại.",
                       "The network was down too long while receiving messages from the phone. Check your connection and choose Sync again."));
        return;
    case Wait::Link:
        if (m_v2Active) failV2LinkWait();
        return;
    case Wait::SessionInfo:
    case Wait::None:
        break;
    }
    if (m_v2Active) {
        endV2OnStall(L("Điện thoại ngừng gửi tin nhắn. Hãy mở Zalo trên điện thoại rồi bấm Đồng bộ lại.",
                       "The phone stopped sending messages. Open Zalo on your phone and choose Sync again."));
    } else if (m_state == WaitingConfirm || m_state == PhonePreparing || m_state == Importing) {
        fail(L("Điện thoại ngừng phản hồi. Hãy mở Zalo trên điện thoại rồi thử lại.",
               "The phone stopped answering. Open Zalo on your phone and try again."));
    }
}

QString MobileHistorySync::L(const char* vi, const char* en) const {
    return QString::fromUtf8(m_lang == "en" ? en : vi);
}

void MobileHistorySync::log(const QString& line) const {
    m_logBuffer.append((QDateTime::currentDateTime().toString(Qt::ISODateWithMs) + " " + line + "\n").toUtf8());
    if (m_logBuffer.size() >= 64 * 1024) {
        flushLog();
    } else if (!m_logFlushTimer.isActive()) {
        m_logFlushTimer.start();
    }
}

void MobileHistorySync::flushLog() const {
    m_logFlushTimer.stop();
    if (m_logBuffer.isEmpty()) return;
    if (m_logPath.isEmpty()) {
        const QString dir = QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)).filePath("logs");
        QDir().mkpath(dir);
        m_logPath = QDir(dir).filePath(QStringLiteral("mobile-sync.log"));
    }
    QFile f(m_logPath);
    const QIODevice::OpenMode mode = (f.exists() && f.size() > kMaxSyncLogBytes)
        ? (QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text)
        : (QIODevice::Append | QIODevice::Text);
    if (f.open(mode)) {
        f.write(m_logBuffer);
    }
    m_logBuffer.clear();
}

bool MobileHistorySync::holdsImportingState(int current, int next, bool v2Active, bool importing) {
    return v2Active && importing && current == Importing && next == PhonePreparing;
}

void MobileHistorySync::setState(int state, const QString& status, int progress) {
    if (holdsImportingState(m_state, state, m_v2Active, m_v2Importing)) return;
    if (m_v2Active && state != Failed && state != Done && state != Idle) progress = qMax(progress, m_lastProgress);
    if (state == m_state && progress == m_lastProgress && status == m_lastStatus) return;
    m_lastProgress = progress;
    m_lastStatus = status;
    log(QStringLiteral("state %1 progress %2").arg(state).arg(progress));
    m_state = state;
    emit stateChanged(state, status, progress);
}

void MobileHistorySync::fail(const QString& reason) {
    if (m_v2Incremental && m_metaSet && v2IncrementalUnsupported(m_v2Phase == V2Phase::Message)) {
        m_metaSet(kMetaIncrementalFailed, QStringLiteral("1"));
    }
    m_v2Incremental = false;
    m_timeout.stop();
    ++m_generation;
    if (m_download) m_download->abort();
    if (m_v2Active) releaseV2Sessions(2);
    resetV2State();
    cleanup();
    log("failed: " + reason);
    flushLog();
    setState(Failed, reason, 0);
}

void MobileHistorySync::cancel() {
    const bool active = m_state == WaitingConfirm || m_state == PhonePreparing || m_state == Importing;
    m_timeout.stop();
    ++m_generation;
    if (m_download) m_download->abort();
    if (m_v2Active) releaseV2Sessions(0);
    resetV2State();
    if (active && m_session && !m_keys.publicKeyBase64.isEmpty()) {
        m_session->cancelPullMobileMessages(m_pcName, m_keys.publicKeyBase64, [](bool, const QJsonValue&, const QString&, int) {});
    }
    cleanup();
    m_importIndex = 0;
    m_importRowOffset = 0;
    m_importedRowsOfConv = 0;
    m_currentConvImported = false;
    if (m_state != Idle) setState(Idle, QString(), 0);
}

void MobileHistorySync::resetV2State() {
    m_v2Active = false;
    m_v2Phase = V2Phase::Conversation;
    m_v2SyncId.clear();
    m_v2OpenSyncIds.clear();
    m_v2ConversationSyncId.clear();
    m_v2HasSession = false;
    m_v2SawLastBatch = false;
    m_v2InFlightDownload = false;
    m_v2WakeUpSent = false;
    m_v2AwaitingAck = false;
    m_v2Request = {};
    m_v2AwaitingLink = false;
    m_v2AckLost = false;
    m_v2Answered = false;
    m_v2Resends = 0;
    m_v2StatusBeforeLink.clear();
    m_v2ExpectedBatches = -1;
    m_v2SeenBatchIdxs.clear();
    m_v2SeenUrls.clear();
    m_v2DownloadQueue.clear();
    m_v2ConvCursor = 0;
    m_v2UssIdx = 0;
    m_v2SessionStart = 0;
    m_v2SessionPartial = false;
    m_v2ListPartial = false;
    m_v2UnfinishedConvs = 0;
    m_stopNote.clear();
    m_v2PendingConvs = {};
    m_v2PendingConvKeys.clear();
    m_v2Checkpoints.clear();
    m_v2UnresolvedIds.clear();
    m_v2Importing = false;
    m_v2Parsing = false;
    m_v2MetaDecoding = false;
    m_v2Spooled.clear();
    m_v2Stream.reset();
    m_v2BatchPartitions = 0;
    m_v2ChunkFirstPartition = 0;
    m_v2Conversations = {};
    m_conversations = {};
    m_ids.clear();
}

void MobileHistorySync::cleanup() {
    m_reader.reset();
    if (!m_workDir.isEmpty()) {
        QDir(m_workDir).removeRecursively();
        m_workDir.clear();
    }
}

void MobileHistorySync::start(const QString& myNoisedUid, const QString& pcName) {
    if (!m_session) return;
    cancel();
    m_myNoisedUid = myNoisedUid;
    m_pcName = pcName;
    m_sawSyncV2 = false;
    const bool forceV2 = qEnvironmentVariableIntValue("ZALOS_FORCE_SYNC_V2") == 1
        || (QCoreApplication::instance() && QCoreApplication::arguments().contains(QLatin1String("--force-sync-v2")));
    m_v2Incremental = false;
    if (forceV2) {
        startV2Fallback(QStringLiteral("debug force_sync_v2"));
        return;
    }
    const bool hasCheckpoints = m_loadCheckpoints && !m_loadCheckpoints().isEmpty();
    if (m_metaGet && v2PreferIncremental(hasCheckpoints ? QStringLiteral("1") : m_metaGet(kMetaPhoneSynced),
                                         m_metaGet(kMetaIncrementalFailed))) {
        m_v2Incremental = true;
        startV2Fallback(QStringLiteral("incremental"));
        return;
    }
    m_keys = generateKeyPair();
    if (m_keys.publicKeyBase64.isEmpty() || m_keys.privateKeyPem.isEmpty()) {
        fail(L("Không tạo được khóa mã hóa cho phiên đồng bộ.", "Couldn't create the encryption key for this sync."));
        return;
    }
    const quint64 gen = ++m_generation;
    setState(WaitingConfirm, L("Đã gửi yêu cầu. Mở Zalo trên điện thoại và bấm Đồng ý để chuyển tin nhắn sang máy tính.",
                               "Request sent. Open Zalo on your phone and tap Allow to transfer messages."), 5);
    armTimeout(Wait::FirstConfirm);
    m_session->pullMobileMessages(m_pcName, m_keys.publicKeyBase64, 0, 0, false,
        [this, gen](bool ok, const QJsonValue&, const QString& error, int code) {
            log(QStringLiteral("pull_mobile_msg ok=%1 code=%2").arg(ok).arg(code));
            if (gen != m_generation || ok) return;
            if (V2::decideFallback(code, false, false) == V2::FallbackTrigger::PullRejected211) {
                startV2Fallback(QStringLiteral("pull_mobile_msg 211 client not supported"));
                return;
            }
            fail(L("Máy chủ từ chối yêu cầu đồng bộ: ", "The server refused the sync request: ")
                 + Network::ErrorCatalog::render(code, error, m_lang == QLatin1String("en")));
        }, m_mobileTempKey);
}

void MobileHistorySync::handleControl(const QJsonObject& content) {
    const QString actType = content.value("act_type").toString();
    const QString act = content.value("act").toString();
    const QJsonValue raw = content.value("data");
    const QJsonObject data = raw.isString() ? QJsonDocument::fromJson(raw.toString().toUtf8()).object() : raw.toObject();
    const bool ours = !m_keys.publicKeyBase64.isEmpty() && data.value("public_key").toString() == m_keys.publicKeyBase64;
    const bool active = m_state == WaitingConfirm || m_state == PhonePreparing;
    log(QStringLiteral("event act_type=%1 act=%2 state=%3 ours=%4 user_action=%5 status=%6 error_code=%7 sync_id=%8 batch=%9")
            .arg(actType, act).arg(m_state).arg(ours).arg(data.value("user_action").toInt(-1))
            .arg(data.value("status").toInt(-1)).arg(data.value("error_code").toInt(0))
            .arg(data.contains("syncId")).arg(data.value("batchType").toInt(-1)));
    if (actType != QLatin1String("syncmsgmb")) {
        if (actType == QLatin1String("transfer_after_login")) {
            const QString key = data.value("tempKey").toString(data.value("temp_key").toString()).trimmed();
            if (!key.isEmpty()) m_mobileTempKey = key;
        }
        if (actType == QLatin1String("transfer_sync2")) {
            if (m_v2Active) {
                handleV2Control(act, data);
                return;
            }
            if (active && !m_sawSyncV2) {
                m_sawSyncV2 = true;
                if (m_wait == Wait::FirstConfirm && m_timeout.isActive()) {
                    m_timeout.start(confirmWaitAfterV2SignalMs(m_timeout.interval() - m_timeout.remainingTime()));
                }
            }
        }
        if (active) {
            Network::ErrorCatalog::trace("phone-sync", QStringLiteral("unhandled event act_type=%1 act=%2 status=%3 while waiting")
                                                           .arg(actType, act).arg(data.value("status").toInt(-1)));
        }
        return;
    }
    if (!active || !ours) return;
    const bool samePc = !data.contains("pc_name") || data.value("pc_name").toString() == m_pcName;
    log(QStringLiteral("control act=%1 samePc=%2 user_action=%3 status=%4 error_code=%5")
            .arg(act).arg(samePc).arg(data.value("user_action").toInt(-1)).arg(data.value("status").toInt(-1))
            .arg(data.value("error_code").toInt(0)));

    if (act == "user_confirm" && samePc) {
        const int action = data.value("user_action").toInt(-1);
        if (action == 1 || action == 3) {
            setState(PhonePreparing, L("Điện thoại đã đồng ý. Đang chờ điện thoại đóng gói và gửi tin nhắn...",
                                       "The phone agreed. Waiting for it to pack and send the messages..."), 15);
            armTimeout(Wait::PhoneBackup);
        } else if (action == 0) {
            fail(L("Yêu cầu đồng bộ đã bị từ chối trên điện thoại.", "The sync request was declined on the phone."));
        } else if (action == 2) {
            fail(L("Điện thoại đang khôi phục dữ liệu nên chưa thể gửi tin nhắn. Hãy thử lại sau.",
                   "The phone is restoring data and can't send messages now. Try again later."));
        }
    } else if (act == "transfer_error" && samePc) {
        switch (classifyTransferError(data)) {
        case TransferErrorKind::PhoneIdle:
            setState(PhonePreparing, L("Hãy mở Zalo trên điện thoại và giữ màn hình sáng để tiếp tục sao lưu.",
                                       "Keep Zalo open on your phone so the backup can continue."), 15);
            break;
        case TransferErrorKind::PhoneActive:
            setState(PhonePreparing, L("Điện thoại đang sao lưu tin nhắn...", "The phone is backing up messages..."), 20);
            armTimeout(Wait::PhoneBackup);
            break;
        case TransferErrorKind::Failed: {
            const int phoneCode = data.value("error_code").toInt();
            Network::ErrorCatalog::trace("phone-sync", QStringLiteral("transfer_error code=%1 name=%2 status=%3")
                                                  .arg(phoneCode).arg(Network::ErrorCatalog::phoneSyncName(phoneCode))
                                                  .arg(data.value("status").toInt(-1)));
            const bool en = m_lang == QLatin1String("en");
            const bool unmapped = Network::ErrorCatalog::phoneSyncName(phoneCode) == QLatin1String("UNMAPPED");
            fail(Network::ErrorCatalog::pick(Network::ErrorCatalog::phoneSyncError(phoneCode), en)
                 + (unmapped ? L(" Nếu bạn dùng iPhone, Zalos có thể chưa hỗ trợ cách đồng bộ của Zalo trên iPhone.",
                                 " If you use an iPhone, Zalos may not support the way Zalo on iPhone syncs yet.")
                             : QString()));
            break;
        }
        case TransferErrorKind::Ignore:
            break;
        }
    } else if (act == "syncmsg_info") {
        onBackupReady(data);
    }
}

void MobileHistorySync::runInSequence(int count, SequenceStep step) {
    auto run = std::make_shared<std::function<void(int)>>();
    *run = [count, step = std::move(step), weak = std::weak_ptr<std::function<void(int)>>(run)](int k) {
        if (k >= count) return;
        auto self = weak.lock();
        if (!self) return;
        step(k, [self, k] { (*self)(k + 1); });
    };
    (*run)(0);
}

void MobileHistorySync::recordIngestDelta(const QHash<QString, int>& drops) {
    for (auto it = drops.constBegin(); it != drops.constEnd(); ++it) m_ingestReasons[it.key()] += it.value();
}

void MobileHistorySync::recordStoreDelta(int inserted, int updated, int deduped, int failed) {
    m_storeInserted += inserted;
    m_storeUpdated += updated;
    m_storeDeduped += deduped;
    m_storeFailed += failed;
}

void MobileHistorySync::importBackupForTesting(const QString& workDir, const QString& ownPlainUid, const QString& ownUid,
                                const QHash<QString, QString>& ids) {
    m_workDir = workDir;
    m_myPlainUid = ownPlainUid;
    m_myNoisedUid = ownUid;
    m_ids = ids;
    m_conversations = PhoneBackup::scan(workDir, ownPlainUid).conversations;
    startBackupImport();
}

void MobileHistorySync::resolveBackupForTesting(const QString& workDir, const QString& ownPlainUid, const QString& ownUid) {
    m_workDir = workDir;
    m_myPlainUid = ownPlainUid;
    m_myNoisedUid = ownUid;
    PhoneBackup::Scan scan = PhoneBackup::scan(workDir, ownPlainUid);
    m_conversations = std::move(scan.conversations);
    resolveIdsAndImport(scan.users, scan.groups);
}

}

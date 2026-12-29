#pragma once

#include <QByteArray>
#include <QDateTime>
#include <QElapsedTimer>
#include <QHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QMap>
#include <QObject>
#include <QPointer>
#include <QSet>
#include <QString>
#include <QStringList>

#include <functional>
#include <memory>
#include <QTimer>
#include <QVector>

#include <optional>

#include "crypto/db_cross.h"
#include "sync/v2/sync_v2_crypto.h"
#include "sync/v2/sync_v2_frames.h"
#include "phone_backup_reader.h"

class QFile;
class QNetworkReply;

namespace Zalos::Core::Network {
class ZaloSession;
}

namespace Zalos::Core::Sync {

class V2BatchStream;

class MobileHistorySync : public QObject {
    Q_OBJECT

public:
    using SequenceStep = std::function<void(int index, std::function<void()> next)>;
    static void runInSequence(int count, SequenceStep step);
    enum State { Idle = 0, WaitingConfirm = 1, PhonePreparing = 2, Importing = 3, Done = 4, Failed = 5 };

    struct KeyPair {
        QString publicKeyBase64;
        QByteArray privateKeyPem;
    };

    using BackupRow = PhoneBackup::Row;
    using BackupConversation = PhoneBackup::Conversation;

    explicit MobileHistorySync(Network::ZaloSession* session, QObject* parent = nullptr);
    ~MobileHistorySync() override;

    void setLanguage(const QString& lang) { m_lang = lang; }
    void setStoreHooks(std::function<QString(const QString&)> metaGet,
                       std::function<void(const QString&, const QString&)> metaSet) {
        m_metaGet = std::move(metaGet);
        m_metaSet = std::move(metaSet);
    }
    void setCheckpointStore(std::function<QHash<QString, qint64>()> load,
                            std::function<void(const QHash<QString, qint64>&)> save) {
        m_loadCheckpoints = std::move(load);
        m_saveCheckpoints = std::move(save);
    }
    int state() const { return m_state; }
    void importBackupForTesting(const QString& workDir, const QString& ownPlainUid, const QString& ownUid,
                                const QHash<QString, QString>& ids);

    void resolveBackupForTesting(const QString& workDir, const QString& ownPlainUid, const QString& ownUid);

    void start(const QString& myNoisedUid, const QString& pcName);
    void cancel();
    void handleControl(const QJsonObject& content);

    void recordStoreDelta(int inserted, int updated, int deduped, int failed);
    void recordIngestDelta(const QHash<QString, int>& drops);

    static KeyPair generateKeyPair();
    static QByteArray rsaDecrypt(const QByteArray& privateKeyPem, const QString& cipherBase64, bool* ok);
    static QString backupKeyText(const QByteArray& plainKey, int format);
    static QString phoneLocalId(const QString& cliMsgId, const QString& sender, const QString& thread);
    static bool isPhoneLocalId(const QString& msgId);
    static QJsonArray toMessages(const BackupConversation& conv, const QHash<QString, QString>& ids,
                                 const QString& myPlainUid, const QString& myNoisedUid, int* skipped = nullptr,
                                 int startRow = 0, int maxRows = -1, QHash<QString, int>* reasons = nullptr,
                                 bool v2Rows = false);
    enum class Wait { None, FirstConfirm, Confirm, PhoneBackup, Download, FirstBatch, BatchIdle, SessionInfo, Link };
    static int waitMs(Wait wait);
    static Wait v2RequestWait(const QString& type);
    static int confirmWaitAfterV2SignalMs(int elapsedMs);
    static int sessionInfoWaitMs(qint64 elapsedMs);
    enum class TransferErrorKind { Ignore, PhoneIdle, PhoneActive, Failed };
    static TransferErrorKind classifyTransferError(const QJsonObject& data);
    static int downloadRetryDelayMs(int httpStatus, int networkError, int attempt, const QByteArray& retryAfter,
                                    const QDateTime& now);
    static Wait drainedQueueWait(bool v2Active, bool fulfilled, bool startedNextSession, bool seenAnyBatch);
    static bool v2SessionFulfilled(bool sawLastBatch, int expectedBatches, int seenBatches);
    static bool spoolV2Batch(const QString& path, const QByteArray& bytes);
    static bool v2SessionDrained(bool queueEmpty, bool downloading, int spooled, bool parsing, bool importing);
    static QString v2PartitionOf(const V2::ParsedSyncV2Conversation& conv);
    static bool v2QueryRange(quint64 phoneLastTs, qint64 checkpoint, qint64* from, qint64* to);
    static QVector<V2::ParsedSyncV2Conversation> v2ConversationsToFetch(
        const QVector<V2::ParsedSyncV2Conversation>& convs, const QHash<QString, qint64>& checkpoints,
        int* upToDate);
    static bool v2PreferIncremental(const QString& syncedMarker, const QString& failedMarker);
    static bool v2IncrementalUnsupported(bool conversationListReceived);
    static QHash<QString, qint64> v2SessionCheckpoints(const QVector<V2::ParsedSyncV2Conversation>& convs, int begin,
                                                       int end, bool partial, const QSet<QString>& unresolved,
                                                       int storeFailures = 0);
    static Wait v2StatusWait(int status, bool seenAnyBatch);
    static bool v2CanRetrySession(int retries);
    static bool v2StallEndsPartially(int conversationsDone);
    static bool holdsImportingState(int current, int next, bool v2Active, bool importing);
    static QString v2PartialStatus(bool english, int conversationsDone, int conversationsTotal);
    static QString v2UnfinishedStatus(bool english, int conversations);
    static int v2MessageSessionProgress(int conversationsDone, int conversationsTotal);
    static int v2DownloadProgress(bool v2Active, int batchType, int lastProgress);
    static int nextRowsPerTick(int current, qint64 elapsedMs);
    static QStringList messageIdsOf(const QJsonArray& messages);
    static QJsonArray withoutSavedMessages(const QJsonArray& messages, const QHash<QString, QString>& savedSenders,
                                           bool sendersTrusted, int* dropped, QHash<QString, QString>* senderFixes);
    bool importingFromV2() const { return m_v2Active; }
    static int v2AckTimeoutMs();
    static bool v2BatchSeen(int indexedBatches, int batchUrls);
    void onV2RequestAcked(int err);
    void onV2RequestSent();
    void onRealtimeStateChanged(bool connected);
    void beginV2MessageSessionForTesting(int conversations, int sessionStart, int retries);
    void beginV2ImportForTesting(const QVector<V2::ParsedSyncV2Conversation>& convs, const V2::SessionRecord& session,
                                 const QString& ownGlobalId, const QString& ownUid,
                                 const QHash<QString, QString>& ids);
    QString receiveV2BatchForTesting(const QByteArray& bytes, bool last);
    qsizetype peakV2RowsHeldForTesting() const { return m_v2PeakRows; }
    void expireTimeoutForTesting() { onTimeout(); }
    int queuedV2BatchesForTesting() const { return int(m_v2DownloadQueue.size()); }
    int v2SessionRetriesForTesting() const { return m_v2SessionRetries; }
    Wait pendingWaitForTesting() const { return m_wait; }
    void armTimeoutForTesting(Wait wait) { armTimeout(wait); }
    int pendingWaitRemainingMsForTesting() const { return m_timeout.remainingTime(); }
    void ageSessionInfoWaitForTesting(qint64 ms) { m_sessionInfoSince -= ms; }
    static QStringList v2IdsToResolve(const QVector<BackupConversation>& convs, const QHash<QString, QString>& known,
                                      const QSet<QString>& unresolved, const QString& ownGlobalId);

signals:
    void stateChanged(int state, const QString& status, int progress);
    void messagesImported(const QJsonArray& messages, bool isGroup);

private:
    struct V2BatchTask {
        int batchType{0};
        QString url;
    };
    struct V2Download {
        V2BatchTask task;
        quint64 generation{0};
        std::shared_ptr<QFile> spool;
        bool tooLarge{false};
        bool spoolFailed{false};
    };

    QString L(const char* vi, const char* en) const;
    void setState(int state, const QString& status, int progress);
    void log(const QString& line) const;
    void flushLog() const;
    void fail(const QString& reason);
    void onTimeout();
    void armTimeout(Wait wait);
    void armSessionInfoWait(bool keepPause);
    void extendSessionInfoWait();
    void onV2SessionInfoMissing();
    void startV2Fallback(const QString& why);
    void sendV2SessionRequest(const QString& type, int priority, const QJsonArray& queries, int ussidx,
                              bool firstOfPhase);
    void dispatchV2Request();
    void waitForV2Link();
    void leaveV2LinkWait();
    void resendV2Request();
    void failV2LinkWait();
    void noteV2Answer();
    void endV2Unacknowledged();
    void releaseV2Sessions(int reason);
    void releaseV2ConversationSession();
    void sendV2ConversationRequest();
    void resetV2Run();
    void resetV2State();
    void importV2Batch();
    void pumpV2();
    void startV2Parse();
    void readNextV2Chunk();
    void failV2Stream(const V2BatchStream& stream);
    void appendV2Conversations(const QVector<V2::ParsedSyncV2Conversation>& convs);
    void noteV2RowsHeld();
    QString v2WorkDir();
    void resolveV2Ids(const QStringList& ids, int attempt);
    void finishImport();
    void importRows();
    void sendNextV2MessageSession();
    void endV2OnStall(const QString& failure);
    void handleV2Control(const QString& act, const QJsonObject& data);
    void processNextV2Download();
    int nextV2DownloadIndex() const;
    void startV2Download(const V2BatchTask& task);
    std::shared_ptr<QFile> openV2Spool();
    void finishV2Download(QNetworkReply* reply, const V2Download& download);
    void keepV2Batch(const QByteArray& bytes);
    void failV2Download(const QString& reason);
    void failV2TooLarge();
    void failV2Storage();
    void startV2MetadataDecode(const QByteArray& bytes);
    void maybeFinishV2();
    V2::KeyPair loadOrCreateV2IdentityKey() const;
    void onBackupReady(const QJsonObject& data);
    void download();
    void decryptAndRead();
    struct NoiseRun;
    void resolveIdsAndImport(const QSet<QString>& users, const QSet<QString>& groups);
    void resolveNoiseBatch(const std::shared_ptr<NoiseRun>& run, int attempt);
    bool keepNoisedIds(const QStringList& asked, const QJsonValue& answer);
    void importNextChunk();
    void cleanup();

    QPointer<Network::ZaloSession> m_session;
    QString m_lang{"en"};
    int m_state{Idle};
    int m_lastProgress{-1};
    QString m_lastStatus;
    QString m_pcName;
    QString m_myNoisedUid;
    KeyPair m_keys;
    QTimer m_timeout;
    mutable QTimer m_logFlushTimer;
    mutable QByteArray m_logBuffer;
    mutable QString m_logPath;
    Wait m_wait{Wait::None};
    QElapsedTimer m_clock;
    qint64 m_sessionInfoSince{0};
    QPointer<QNetworkReply> m_download;
    QString m_workDir;

    QString m_myPlainUid;
    QString m_url;
    QString m_fileName;
    QString m_encryptedKey;
    QString m_checksum;
    qint64 m_expectedSize{0};
    bool m_writeFailed{false};
    bool m_sawSyncV2{false};
    QString m_mobileTempKey;
    int m_downloadAttempt{0};
    int m_format{0};
    int m_expectedMessages{0};

    QVector<BackupConversation> m_conversations;
    void readNextPage();
    void startBackupImport();
    void resetImportCounters(bool v2Rows);
    QHash<QString, QString> m_ids;
    int m_importIndex{0};
    int m_importRowOffset{0};
    int m_importedRowsOfConv{0};
    std::shared_ptr<PhoneBackup::Reader> m_reader;
    bool m_currentConvImported{false};
    int m_importedMessages{0};
    int m_importedConversations{0};
    int m_skipped{0};
    QHash<QString, int> m_skipReasons;
    int m_storeInserted{0};
    int m_storeUpdated{0};
    int m_storeDeduped{0};
    int m_storeFailed{0};
    QHash<QString, int> m_ingestReasons;
    quint64 m_generation{0};

    enum class V2Phase { Conversation, Message };
    bool m_v2Active{false};
    V2Phase m_v2Phase{V2Phase::Conversation};
    QString m_v2SyncId;
    QStringList m_v2OpenSyncIds;
    QString m_v2ConversationSyncId;
    QString m_v2OwnGlobalId;
    QSet<QString> m_v2UnresolvedIds;
    QSet<QString> m_importedConvKeys;
    bool m_v2Importing{false};
    int m_v2PartialSessions{0};
    int m_v2UnfinishedConvs{0};
    bool m_v2ListPartial{false};
    int m_v2SessionRetries{0};
    QStringList m_v2Spooled;
    std::shared_ptr<V2BatchStream> m_v2Stream;
    int m_v2BatchPartitions{0};
    int m_v2ChunkFirstPartition{0};
    qsizetype m_v2PeakRows{0};
    bool m_v2Parsing{false};
    bool m_v2MetaDecoding{false};
    int m_v2SpoolSeq{0};
    int m_v2SessionStart{0};
    int m_sessionTicks0{0};
    qint64 m_sessionConvert0{0};
    qint64 m_sessionSave0{0};
    int m_sessionFailed0{0};
    int m_rowsPerTick{50};
    int m_importTicks{0};
    qint64 m_importConvertMs{0};
    qint64 m_importSaveMs{0};
    bool m_importV2Rows{false};
    V2::KeyPair m_v2Ik;
    V2::KeyPair m_v2Ek;
    V2::SessionRecord m_v2Session;
    bool m_v2HasSession{false};
    bool m_v2SawLastBatch{false};
    bool m_v2InFlightDownload{false};
    bool m_v2WakeUpSent{false};
    bool m_v2AwaitingAck{false};
    QJsonObject m_v2Request;
    bool m_v2AwaitingLink{false};
    bool m_v2AckLost{false};
    bool m_v2Answered{false};
    int m_v2Resends{0};
    QString m_v2StatusBeforeLink;
    int m_v2ExpectedBatches{-1};
    int m_v2ConvCursor{0};
    int m_v2UssIdx{0};
    QSet<int> m_v2SeenBatchIdxs;
    QSet<QString> m_v2SeenUrls;
    QVector<V2BatchTask> m_v2DownloadQueue;
    QVector<V2::ParsedSyncV2Conversation> m_v2PendingConvs;
    QHash<QString, qint64> m_v2Checkpoints;
    bool m_v2SessionPartial{false};
    QString m_stopNote;
    std::function<QHash<QString, qint64>()> m_loadCheckpoints;
    std::function<void(const QHash<QString, qint64>&)> m_saveCheckpoints;
    std::function<QString(const QString&)> m_metaGet;
    std::function<void(const QString&, const QString&)> m_metaSet;
    bool m_v2Incremental{false};
    QSet<QString> m_v2PendingConvKeys;
    QVector<BackupConversation> m_v2Conversations;
};

}

#pragma once

#include <QtQml/qqmlregistration.h>

#include <QObject>
#include <QString>
#include <QHash>
#include <QStringList>
#include <QSet>
#include <QJsonObject>
#include <QPair>
#include <QVariantList>
#include <atomic>
#include <functional>
#include <QVector>

#include <memory>

#include "../db/sqlite_db.h"
#include "models/conversation_model.h"
#include "models/message_model.h"

namespace Zalos::Core::Offline {

class OfflineBackfillThread;

struct FriendRecord {
    bool close{false};
    qint64 quietTs{0};
    QString note{};
    int remindDays{0};
    qint64 remindFrom{0};
    qint64 remindShown{0};

    friend bool operator==(const FriendRecord&, const FriendRecord&) = default;
};

struct ChatActivity {
    int messages{0};
    qint64 firstTs{0};
    qint64 lastTs{0};
};

class ZaloOfflineStore : public QObject {
    Q_OBJECT
    QML_ANONYMOUS

    Q_PROPERTY(QString syncState READ syncState NOTIFY syncStateChanged FINAL)

public:
    explicit ZaloOfflineStore(QObject* parent = nullptr);
    explicit ZaloOfflineStore(const QString& databasePath, QObject* parent = nullptr);
    ~ZaloOfflineStore();

    QString syncState() const { return m_syncState; }



    struct CachedProfile {
        QString id;
        QString name;
        QString avatar;
        bool isGroup{false};
        int memberCount{0};
        bool isFriend{false};
        bool isOfficial{false};
    };

    bool initializeDatabase(const QString& customPath = QString());
    bool isDatabaseOpen() const { return m_db.isOpen(); }
    QString databasePath() const { return m_dbPath; }
    bool snapshotTo(const QString& destPath);
    bool flushBatch();
    static bool snapshotAt(const QString& dbPath, const QString& destPath, const QString& owner = QString());
    static std::unique_ptr<ZaloOfflineStore> openWorker(const QString& dbPath, bool ftsAvailable);
    struct ExportSummary {
        qint64 dbBytes{0};
        int messageCount{0};
        int conversationCount{0};
    };
    static ExportSummary exportSummaryAt(const QString& dbPath);
    struct AttachmentCandidate {
        QString convId;
        QString messageType;
        QString messageId;
        QString importedId;
        QString storedMediaUrl;
        QString storedHref;
        QString mediaUrl;
        QString href;
        qint64 fileSize{0};
    };
    struct MergeResult {
        bool ok{false};
        bool busy{false};
        bool cancelled{false};
        int messagesAdded{0};
        int conversationsAdded{0};
        QString error;
        QVector<AttachmentCandidate> attachments;
    };
    struct MergeOptions {
        QString owner;
        const std::atomic<bool>* cancel{nullptr};
        bool background{false};
        int chunkRows{200};
        std::function<void(qreal)> progress;
    };
    bool restoreAttachment(const AttachmentCandidate& candidate);
    using ArchivedFn = std::function<bool(const QString& url)>;
    static void keepArchivedAttachment(const Models::MessageItem& stored, Models::MessageItem* rebuilt,
                                       const ArchivedFn& archived);
    void setArchivedLookup(ArchivedFn archived) { m_archived = std::move(archived); }
    MergeResult mergeFromSnapshot(const QString& snapshotPath) { return mergeFromSnapshot(snapshotPath, MergeOptions()); }
    MergeResult mergeFromSnapshot(const QString& snapshotPath, const MergeOptions& options);
    MergeResult mergePcSnapshot(const QString& snapshotPath) { return mergePcSnapshot(snapshotPath, MergeOptions()); }
    MergeResult mergePcSnapshot(const QString& snapshotPath, const MergeOptions& options);
    Db::Database& databaseForTesting() { return m_db; }

    static constexpr int kReparseChunkRows = 500;
    static constexpr const char* kSqlCreateMessagesFts =
        "CREATE VIRTUAL TABLE IF NOT EXISTS messages_fts USING fts5(body, tokenize = 'unicode61 remove_diacritics 2', prefix = '2 3');";

    static constexpr const char* kSqlFindCliDuplicates =
        "SELECT id, sender_id FROM messages WHERE conv_id = :conv AND cli_msg_id = :cli AND cli_msg_id <> '' "
        "AND id <> :id;";
    static constexpr const char* kSqlTsByCliId =
        "SELECT ts, conv_id FROM messages WHERE cli_msg_id = :cli AND cli_msg_id <> '' LIMIT 1;";
    static constexpr const char* kSqlIdByCliId =
        "SELECT id FROM messages WHERE cli_msg_id = :cli AND cli_msg_id <> '' LIMIT 1;";
    static constexpr const char* kSqlNextExpiry = "SELECT MIN(expire_on) FROM messages WHERE expire_on > 0 AND expire_on > :now;";
    static constexpr const char* kSqlRecentMissedCalls =
        "SELECT id, conv_id, sender_id, sender_name, text, ts, is_group FROM messages "
        "WHERE message_type = 'call' AND is_mine = 0 AND is_recalled = 0 "
        "AND (text LIKE 'Cuộc gọi % nhỡ' OR text LIKE 'Missed % call') "
        "ORDER BY ts DESC LIMIT :limit;";
    static constexpr const char* kSqlMarkDirectSeen =
        "UPDATE messages SET status = 'seen' "
        "WHERE conv_id = :conv AND is_mine = 1 "
        "AND ts <= (SELECT ts FROM messages WHERE id = :id AND conv_id = :conv) "
        "AND status IN ('', 'sent', 'delivered');";
    static constexpr const char* kSqlUnreadRaws =
        "SELECT m.conv_id, m.raw FROM conversations c "
        "CROSS JOIN read_points r ON r.conv_id = c.id "
        "CROSS JOIN messages m ON m.conv_id = c.id "
        "WHERE c.unread_count > 0 "
        "AND m.ts >= COALESCE((SELECT p.ts FROM messages p WHERE p.id = r.msg_id AND p.conv_id = r.conv_id), 0) - 60000 "
        "AND m.is_mine = 0 AND m.is_recalled = 0 AND m.raw IS NOT NULL "
        "AND m.id <> '' AND m.id NOT GLOB '*[^0-9]*' "
        "AND CAST(r.msg_id AS INTEGER) > 0 "
        "AND CAST(m.id AS INTEGER) > CAST(r.msg_id AS INTEGER);";
    static constexpr const char* kSqlIdByConvAndCliId =
        "SELECT id FROM messages WHERE conv_id = :c AND cli_msg_id = :cli AND cli_msg_id <> '' LIMIT 1;";
    QString ownerUid() const;
    bool bindOwner(const QString& uid);
    void clearCache();
    bool saveConversation(const Models::ConversationItem& item);
    QHash<QString, QString> loadReadPoints();
    bool saveReadPoint(const QString& convId, const QString& msgId);
    QVector<Models::ConversationItem> loadConversations();
    bool saveMessage(const QString& convId, const Models::MessageItem& item, const QJsonObject& raw = {},
                     bool isGroup = false);
    struct SaveStats {
        int inserted{0};
        int updated{0};
        int deduped{0};
        int failed{0};
    };
    SaveStats saveStats() const { return m_saveStats; }
    bool recordGroupSeen(const QString& msgId, const QString& userId);
    bool markDirectSeenUpTo(const QString& convId, const QString& msgId);
    QVector<Models::MessageItem> loadMessages(const QString& convId, QHash<QString, QJsonObject>* raws = nullptr,
                                              int limit = 2000, qint64 beforeTs = 0);
    struct MessagePage {
        QVector<Models::MessageItem> rows;
        QHash<QString, QJsonObject> raws;
        bool ok{false};
    };
    static MessagePage readPageAt(const QString& dbPath, const QString& convId, qint64 beforeTs, int limit);
    QHash<QString, Models::MessageItem> loadLatestMessages(const QStringList& convIds);
    QJsonObject rawMessage(const QString& msgId) const;

    struct SearchHit {
        QString msgId;
        QString convId;
        QString senderName;
        QString text;
        qint64 ts{0};
        QString senderId;
        QString senderAvatar;
        bool isMine{false};
        QString messageType;
    };
    QVector<SearchHit> searchMessages(const QString& query, const QString& convId = QString(), int limit = 200) const;
    struct RevealPlan {
        enum class Outcome { Ready, TooFar, Missing };
        Outcome outcome{Outcome::Missing};
        QVector<Models::MessageItem> rows;
        QHash<QString, QJsonObject> raws;
    };
    static RevealPlan planRevealAt(const QString& dbPath, const QString& convId, const QString& msgId, qint64 oldest,
                                   int maxGap);
    static QVector<int> countIncomingAfterAt(const QString& dbPath, const QVector<QPair<QString, qulonglong>>& queries);
    struct ReadTail {
        QString convId;
        qulonglong newest{0};
        QVector<Models::MessageItem> incoming;
        QHash<QString, QJsonObject> raws;
    };
    static QVector<ReadTail> readTailsAt(const QString& dbPath, const QVector<QPair<QString, qint64>>& queries,
                                         int incomingLimit);
    static bool deleteMessagesUpToAt(const QString& dbPath, const QString& convId, const QString& lastMsgId,
                                     bool wholeConversation);
    bool dropEmptyConversation(const QString& convId);
    static QVector<SearchHit> searchMessagesAt(const QString& dbPath, const QString& query, const QString& convId, int limit,
                                               bool ftsUsable);
    static QVector<SearchHit> searchMessagesOn(const Db::Database& db, const QString& query, const QString& convId, int limit,
                                               bool ftsUsable);
    bool ftsReady() const { return m_ftsAvailable && m_ftsReady; }
    static QString ftsQuery(const QString& input);
    bool ftsAvailable() const { return m_ftsAvailable; }
    void setFtsAvailableForTesting(bool available) { m_ftsAvailable = available; }
    qint64 messageTs(const QString& msgId, QString* convId = nullptr) const;
    QString latestOwnMessageIdAtOrBefore(const QString& convId, qint64 ts) const;
    int countIncomingAfter(const QString& convId, qulonglong readPoint) const;
    using RawMatcher = std::function<bool(const QJsonObject& raw)>;
    QSet<QString> conversationsWithUnreadMatching(const RawMatcher& matches) const;
    bool hasAnyMessages() const;
    int countMessagesUpTo(int limit) const;
    static QByteArray encodeRaw(const QJsonObject& raw);
    static QJsonObject decodeRaw(const QVariant& stored);
    static QJsonObject recalledRaw(const QJsonObject& raw);
    void maintenance();
    void shrinkMemory();
    bool markRecalled(const QString& convId, const QString& msgId, const QString& placeholder);
    bool deleteMessage(const QString& msgId);
    struct Tombstone {
        QString kind;
        QString actor;
        QString text;
    };
    Tombstone tombstoneFor(const QString& convId, const QString& msgId, const QString& senderId) const;
    QHash<QString, Tombstone> tombstonesForConversation(const QString& convId) const;
    bool recordRecall(const QString& convId, const QString& msgId, const QString& kind, const QString& actor,
                      const QString& placeholder, qint64 ts);
    static qint64 expiryOf(const QJsonObject& raw, qint64 ts);
    static bool isAnimatedImageHref(const QString& msgType, const QString& href);
    QVector<QPair<QString, QString>> purgeExpired(qint64 now);
    qint64 nextExpiry(qint64 now) const;
    QString metaValue(const QString& key) const;
    void setMetaValue(const QString& key, const QString& value);
    using StoredReparseFn = std::function<bool(const QJsonObject& raw, bool isGroup, Models::MessageItem* out)>;
    bool reparseStoredChunk(const StoredReparseFn& fn, qint64& afterRowId, int limit, QSet<QString>& touched,
                            const ArchivedFn& archived = {});
    bool saveProfile(const CachedProfile& profile);
    QString pragmaForTesting(const QString& name) const;
    QStringList searchPlanForTesting(const QString& query, const QString& convId) const;
    struct ReactionEvent {
        QString uid;
        QString icon;
        QString eventId;
        qint64 ts{0};
    };
    bool addReactionEvent(const QString& msgId, const QString& uid, const QString& icon, const QString& eventId, qint64 ts);
    bool removeReactionEvent(const QString& msgId, const QString& eventId);
    bool clearReactions(const QString& msgId, const QString& uid, qint64 clearTs = 0);
    QVector<ReactionEvent> reactionEventsOf(const QString& msgId) const;
    QSet<QString> reactedMessageIds(const QStringList& ids) const;
    static QSet<QString> reactedMessageIds(const Db::Database& db, const QStringList& ids);
    QHash<QString, QString> savedMessageSenders(const QStringList& ids) const;
    int correctMessageSenders(const QHash<QString, QString>& senders);
    QHash<QString, qint64> syncCheckpoints();
    QSet<QString> existingMessageIds(const QStringList& ids);
    struct ServerCopyCandidate {
        QString id;
        bool mine{false};
        QString senderId;
    };
    using ServerCopyMap = QHash<QString, QVector<ServerCopyCandidate>>;
    ServerCopyMap serverCopiesFor(const QString& convId, const QStringList& cliIds);
    bool saveSyncCheckpoints(const QHash<QString, qint64>& checkpoints);
    struct UnreadReaction {
        QString msgId;
        QString eventId;
        QString uid;
        QString icon;
        qint64 ts{0};
        qint64 msgTs{0};
    };
    bool addUnreadReaction(const QString& convId, const QString& msgId, const QString& eventId, const QString& uid,
                           const QString& icon, qint64 ts);
    bool removeUnreadReactions(const QString& msgId, const QString& uid = QString());
    bool settleParkedReactions(const QString& parkedId, const QString& msgId, bool keepUnread);
    QVector<UnreadReaction> unreadReactionsOf(const QString& convId) const;
    struct UnreadReactionRow {
        QString convId;
        UnreadReaction reaction;
        QString messageText;
    };
    QVector<UnreadReactionRow> recentUnreadReactions(int limit) const;
    struct MissedCallRow {
        QString msgId;
        QString convId;
        QString senderId;
        QString senderName;
        QString text;
        qint64 ts{0};
        bool isGroup{false};
    };
    QVector<MissedCallRow> recentMissedCalls(int limit) const;
    int isMineMessage(const QString& msgId) const;
    QString resolveMessageIdByCliId(const QString& convId, const QString& cliMsgId) const;
    QString messageText(const QString& msgId) const;
    bool setMessageReaction(const QString& msgId, const QString& summary);
    QVector<CachedProfile> loadProfiles();
    QHash<QString, FriendRecord> loadFriendBook(const QString& owner) const;
    bool saveFriendRecord(const QString& owner, const QString& uid, const FriendRecord& record);
    QHash<QString, QString> loadBirthdays() const;
    void saveBirthdays(const QHash<QString, QString>& days);
    static QHash<QString, ChatActivity> chatActivityAt(const QString& dbPath);
    bool beginBatch();
    bool endBatch();

    void setOfflineActive(bool active);
    void startSyncRecovery();

signals:
    void syncStateChanged(const QString& state);

private:
    struct WorkerTag {};
    void createFriendBook();
    class MergeRun;
    ZaloOfflineStore(WorkerTag, const QString& dbPath, bool ftsAvailable);

    bool m_worker{false};
    QString m_syncState{"CONNECTED"};
    QString m_dbPath;
    Db::Database m_db;
    std::unique_ptr<Db::Query> m_saveMessageQuery;
    std::unique_ptr<Db::Query> m_saveConversationQuery;
    std::unique_ptr<Db::Query> m_saveProfileQuery;
    std::unique_ptr<Db::Query> m_groupSeenSelectQuery;
    std::unique_ptr<Db::Query> m_groupSeenUpdateQuery;
    std::unique_ptr<Db::Query> m_messageExistsQuery;
    ArchivedFn m_archived;
    SaveStats m_saveStats;
    std::unique_ptr<Db::Query> m_checkCliMsgQuery;
    std::unique_ptr<Db::Query> m_deleteMessageByIdQuery;
    mutable std::unique_ptr<Db::Query> m_tombstoneQuery;
    std::unique_ptr<Db::Query> m_ftsRowidQuery;
    std::unique_ptr<Db::Query> m_ftsCheckQuery;
    std::unique_ptr<Db::Query> m_ftsDeleteQuery;
    std::unique_ptr<Db::Query> m_ftsInsertQuery;
    std::unique_ptr<Db::Query> m_addReactionEventQuery;
    mutable std::unique_ptr<Db::Query> m_idByCliIdQuery;
    mutable std::unique_ptr<Db::Query> m_idByConvAndCliIdQuery;
    std::unique_ptr<Db::Query> m_addUnreadReactionQuery;
    std::unique_ptr<Db::Query> m_setMessageReactionQuery;
    mutable std::unique_ptr<Db::Query> m_isMineMessageQuery;
    mutable std::unique_ptr<Db::Query> m_messageTextQuery;
    mutable QString m_ownerUid;
    mutable bool m_ownerUidLoaded{false};
    bool m_ftsAvailable{false};
    bool m_ftsReady{false};
    bool m_inlineBackfill{false};
    int m_batchDepth{0};
    int m_tombstoneInserts{0};
    std::unique_ptr<OfflineBackfillThread> m_backfill;
    void resetCachedQueries();
    bool claimMerge(MergeResult& result);
    bool mergeByRowid(MergeRun& run, const QString& table, const std::function<bool(const QString& range)>& work);
    bool mergeFriendBook(MergeRun& run);
    bool mergeMessageChunk(MergeRun& run, const QString& range, bool hasSeenUids, bool hasExpireOn);
    void closeDatabase();
    bool beginWriteTransaction();
    void startBackfill();
    void retireBackfill();
    bool backfillPending() const;
    void onBackfillFinished();
    void indexMessage(const QString& msgId, const Models::MessageItem& item, qint64 newRowid = -1);
    void scrubRecalled(const QString& msgId);
    void upsertTombstone(const QString& convId, const QString& msgId, const QString& kind, const QString& actor,
                         const QString& text, qint64 ts);
};

}

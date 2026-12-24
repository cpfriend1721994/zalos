#include "offline_store.h"

#include "offline_store_internal.h"
#include "offline_backfill.h"
#include "../db/sqlite_db.h"

#include <QDateTime>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStandardPaths>

namespace Zalos::Core::Offline {

using namespace StoreInternal;

namespace {
constexpr int kStoreBusyMs = 5000;
constexpr int kWorkerBusyMs = 200;
}

ZaloOfflineStore::ZaloOfflineStore(QObject* parent)
    : QObject(parent) {
    initializeDatabase();
}

ZaloOfflineStore::ZaloOfflineStore(const QString& databasePath, QObject* parent)
    : QObject(parent) {
    m_inlineBackfill = true;
    if (!databasePath.isEmpty()) initializeDatabase(databasePath);
}

ZaloOfflineStore::ZaloOfflineStore(WorkerTag, const QString& dbPath, bool ftsAvailable)
    : m_worker(true), m_ftsAvailable(ftsAvailable), m_ftsReady(ftsAvailable) {
    if (dbPath.isEmpty() || !QFileInfo::exists(dbPath)) return;
    m_db = Db::Database::open(dbPath, Db::OpenMode::ReadWrite);
    if (!m_db.isOpen()) return;
    m_dbPath = dbPath;
    Db::Query q(m_db);
    q.exec(QStringLiteral("PRAGMA synchronous=NORMAL;"));
    q.exec(QStringLiteral("PRAGMA temp_store=MEMORY;"));
    m_db.pollWhenBusy(kWorkerBusyMs);
}

std::unique_ptr<ZaloOfflineStore> ZaloOfflineStore::openWorker(const QString& dbPath, bool ftsAvailable) {
    std::unique_ptr<ZaloOfflineStore> store(new ZaloOfflineStore(WorkerTag{}, dbPath, ftsAvailable));
    return store->isDatabaseOpen() ? std::move(store) : nullptr;
}

ZaloOfflineStore::~ZaloOfflineStore() {
    if (m_worker) {
        resetCachedQueries();
        m_db.close();
        return;
    }
    retireBackfill();
    resetCachedQueries();
    maintenance();
    closeDatabase();
}

void ZaloOfflineStore::closeDatabase() {
    if (m_db.isOpen()) {
        if (m_batchDepth > 0) {
            m_db.commit();
            m_batchDepth = 0;
        }
        Db::Query q(m_db);
        q.exec(QStringLiteral("PRAGMA wal_checkpoint(TRUNCATE);"));
        m_db.close();
    }
    m_db = Db::Database();
}

void ZaloOfflineStore::resetCachedQueries() {
    m_saveMessageQuery.reset();
    m_saveConversationQuery.reset();
    m_saveProfileQuery.reset();
    m_groupSeenSelectQuery.reset();
    m_groupSeenUpdateQuery.reset();
    m_messageExistsQuery.reset();
    m_checkCliMsgQuery.reset();
    m_deleteMessageByIdQuery.reset();
    m_tombstoneQuery.reset();
    m_ftsRowidQuery.reset();
    m_ftsCheckQuery.reset();
    m_ftsDeleteQuery.reset();
    m_ftsInsertQuery.reset();
    m_addReactionEventQuery.reset();
    m_addUnreadReactionQuery.reset();
    m_setMessageReactionQuery.reset();
    m_isMineMessageQuery.reset();
    m_messageTextQuery.reset();
    m_idByCliIdQuery.reset();
    m_idByConvAndCliIdQuery.reset();
}

namespace {

void ensureColumns(const Db::Database& db, const QString& table, const QList<std::pair<QString, QString>>& columns) {
    QSet<QString> existing;

    Db::Query info(db);
    info.exec(QStringLiteral("PRAGMA table_info(%1);").arg(table));
    while (info.next()) existing.insert(info.textAt(1));
    for (const auto& [column, type] : columns) {
        if (existing.contains(column)) continue;
        Db::Query alter(db);
        alter.exec(QStringLiteral("ALTER TABLE %1 ADD COLUMN %2 %3;").arg(table, column, type));
    }
}

void ensureTombstoneSchema(const Db::Database& db) {
    Db::Query q(db);
    q.exec(QStringLiteral("CREATE TABLE IF NOT EXISTS message_tombstones ("
           "conv_id TEXT NOT NULL, msg_id TEXT NOT NULL, kind TEXT NOT NULL, actor TEXT NOT NULL DEFAULT '', "
           "text TEXT NOT NULL DEFAULT '', ts INTEGER NOT NULL DEFAULT 0, PRIMARY KEY (conv_id, msg_id));"));
    q.exec(QStringLiteral("CREATE INDEX IF NOT EXISTS idx_message_tombstones_ts ON message_tombstones(ts);"));
}

}

bool ZaloOfflineStore::initializeDatabase(const QString& customPath) {
    QString dbPath = customPath;
    if (dbPath.isEmpty()) {
        QString baseDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
        QDir().mkpath(baseDir);
        dbPath = QDir(baseDir).filePath("offline.db");
    }

    retireBackfill();
    m_ftsReady = false;
    resetCachedQueries();
    closeDatabase();
    m_db = Db::Database::open(dbPath, Db::OpenMode::ReadWriteCreate);
    if (!m_db.isOpen()) {
        m_dbPath.clear();
        return false;
    }
    m_dbPath = dbPath;
    m_ownerUid.clear();
    m_ownerUidLoaded = false;
    QFile::setPermissions(dbPath, QFileDevice::ReadOwner | QFileDevice::WriteOwner);

    Db::Query q(m_db);
    q.exec(QStringLiteral("PRAGMA journal_mode=WAL;"));
    q.exec(QStringLiteral("PRAGMA synchronous=NORMAL;"));
    q.exec(QStringLiteral("PRAGMA cache_size=-4096;"));
    m_db.pollWhenBusy(kStoreBusyMs);
    q.exec(QStringLiteral("PRAGMA temp_store=MEMORY;"));
    q.exec(QStringLiteral("PRAGMA mmap_size=0;"));
    q.exec(QStringLiteral("CREATE TABLE IF NOT EXISTS meta (key TEXT PRIMARY KEY, value TEXT);"));
    q.exec(QStringLiteral("CREATE TABLE IF NOT EXISTS conversations ("
           "id TEXT PRIMARY KEY, "
           "name TEXT, "
           "last_message TEXT, "
           "timestamp_str TEXT, "
           "unread_count INTEGER, "
           "is_online INTEGER, "
           "is_pinned INTEGER, "
           "avatar_url TEXT, "
           "category TEXT, "
           "sender_prefix TEXT"
           ");"));
    ensureColumns(m_db, "conversations", {{"last_ts", "INTEGER DEFAULT 0"}, {"is_group", "INTEGER DEFAULT 0"},
                                          {"is_muted", "INTEGER DEFAULT 0"}, {"member_count", "INTEGER DEFAULT 0"}});

    q.exec(QStringLiteral("CREATE TABLE IF NOT EXISTS messages ("
           "id TEXT PRIMARY KEY, "
           "conv_id TEXT, "
           "sender_name TEXT, "
           "text TEXT, "
           "time_str TEXT, "
           "is_mine INTEGER, "
           "is_e2ee INTEGER, "
           "reaction TEXT, "
           "message_type TEXT, "
           "media_url TEXT"
           ");"));
    ensureColumns(m_db, "messages", {{"ts", "INTEGER DEFAULT 0"}, {"sender_id", "TEXT"},
                                     {"sender_avatar", "TEXT"}, {"status", "TEXT"},
                                     {"is_recalled", "INTEGER DEFAULT 0"}, {"cli_msg_id", "TEXT"},
                                     {"quote_msg_id", "TEXT"}, {"quote_sender", "TEXT"},
                                     {"quote_text", "TEXT"}, {"is_group", "INTEGER DEFAULT 0"},
                                     {"raw", "TEXT"}, {"href", "TEXT"},
                                     {"file_size", "INTEGER DEFAULT 0"}, {"expire_on", "INTEGER DEFAULT 0"},
                                     {"seen_uids", "TEXT DEFAULT ''"}});
    q.exec(QStringLiteral("CREATE INDEX IF NOT EXISTS idx_messages_conv_ts ON messages(conv_id, ts);"));
    q.exec(QStringLiteral("CREATE INDEX IF NOT EXISTS idx_messages_conv_cli ON messages(conv_id, cli_msg_id) WHERE cli_msg_id <> '';"));
    q.exec(QStringLiteral("CREATE INDEX IF NOT EXISTS idx_messages_cli ON messages(cli_msg_id) WHERE cli_msg_id <> '';"));
    q.exec(QStringLiteral("CREATE INDEX IF NOT EXISTS idx_messages_expire ON messages(expire_on) WHERE expire_on > 0;"));
    q.exec(QStringLiteral("CREATE INDEX IF NOT EXISTS idx_messages_missed_call ON messages(ts) "
           "WHERE message_type = 'call' AND is_mine = 0 AND is_recalled = 0;"));
    q.exec(QStringLiteral("CREATE TABLE IF NOT EXISTS sync_checkpoints (partition TEXT PRIMARY KEY, synced_to INTEGER NOT NULL DEFAULT 0);"));

    q.exec(QStringLiteral("CREATE TABLE IF NOT EXISTS reactions (msg_id TEXT, uid TEXT, icon TEXT, ts INTEGER DEFAULT 0, "
           "PRIMARY KEY (msg_id, uid));"));
    q.exec(QStringLiteral("CREATE TABLE IF NOT EXISTS reaction_events (msg_id TEXT, uid TEXT, icon TEXT, event_id TEXT, "
           "ts INTEGER DEFAULT 0, PRIMARY KEY (msg_id, event_id));"));
    q.exec(QStringLiteral("INSERT OR IGNORE INTO reaction_events (msg_id, uid, icon, event_id, ts) "
           "SELECT msg_id, uid, icon, 'legacy:' || uid, ts FROM reactions;"));
    q.exec(QStringLiteral("DELETE FROM reactions;"));

    q.exec(QStringLiteral("CREATE TABLE IF NOT EXISTS read_points (conv_id TEXT PRIMARY KEY, msg_id TEXT NOT NULL);"));
    ensureTombstoneSchema(m_db);
    q.exec(QStringLiteral("CREATE TABLE IF NOT EXISTS unread_reactions (conv_id TEXT, msg_id TEXT, event_id TEXT, uid TEXT, "
           "icon TEXT, ts INTEGER DEFAULT 0, PRIMARY KEY (msg_id, event_id));"));
    q.exec(QStringLiteral("CREATE INDEX IF NOT EXISTS idx_unread_reactions_conv ON unread_reactions(conv_id);"));

    q.exec(QStringLiteral("CREATE TABLE IF NOT EXISTS profiles ("
           "id TEXT PRIMARY KEY, name TEXT, avatar TEXT, is_group INTEGER DEFAULT 0, "
           "member_count INTEGER DEFAULT 0, is_friend INTEGER DEFAULT 0);"));
    ensureColumns(m_db, "profiles", {{"is_oa", "INTEGER DEFAULT 0"}});

    q.exec(QStringLiteral("DROP TABLE IF EXISTS recalled_archive;"));

    m_ftsAvailable = q.exec(QString::fromLatin1(kSqlCreateMessagesFts));
    if (m_ftsAvailable) {
        q.prepare(QStringLiteral("SELECT 1 FROM sqlite_master WHERE type = 'table' AND name = 'messages_fts' AND sql LIKE '%prefix%';"));
        const bool prefixIndexed = q.exec() && q.next();
        q.finish();
        if (!prefixIndexed) q.exec(QStringLiteral("DELETE FROM meta WHERE key IN ('fts_version', 'fts_cursor');"));
        q.exec(QStringLiteral("CREATE TRIGGER IF NOT EXISTS messages_fts_delete AFTER DELETE ON messages BEGIN "
               "DELETE FROM messages_fts WHERE rowid = old.rowid; END;"));
        q.exec(QStringLiteral("CREATE TRIGGER IF NOT EXISTS messages_fts_recall AFTER UPDATE OF is_recalled ON messages "
               "WHEN new.is_recalled = 1 BEGIN DELETE FROM messages_fts WHERE rowid = old.rowid; END;"));
    } else {
        qWarning() << "SQLite without FTS5: message search covers the loaded history only";
        q.exec(QStringLiteral("DROP TRIGGER IF EXISTS messages_fts_delete;"));
        q.exec(QStringLiteral("DROP TRIGGER IF EXISTS messages_fts_recall;"));
    }

    startBackfill();
    return true;
}

bool ZaloOfflineStore::beginWriteTransaction() {
    Db::Query begin(m_db);
    return begin.exec(QStringLiteral("BEGIN IMMEDIATE;"));
}

bool ZaloOfflineStore::backfillPending() const {
    if (metaValue(QStringLiteral("dedup_cli_version")) != QLatin1String("1")) return true;
    if (metaValue(QStringLiteral("raw_codec")) != QLatin1String("z1")) return true;
    if (metaValue(QStringLiteral("media_label_cleanup")) != QLatin1String("1")) return true;
    if (metaValue(QStringLiteral("ttl_version")) != QLatin1String("2")) return true;
    if (metaValue(QStringLiteral("recall_scrub_version")) != QLatin1String("1")) return true;
    if (metaValue(QStringLiteral("ts_index_version")) != QLatin1String("1")) return true;
    if (metaValue(QStringLiteral("unseen_index_version")) != QLatin1String("1")) return true;
    return m_ftsAvailable && metaValue(QStringLiteral("fts_version")) != QLatin1String("2");
}

void ZaloOfflineStore::startBackfill() {
    if (!backfillPending()) {
        m_ftsReady = m_ftsAvailable;
        return;
    }
    if (m_inlineBackfill) {
        BackfillOptions options;
        options.includeFts = m_ftsAvailable;
        m_ftsReady = m_ftsAvailable && runOfflineBackfill(m_dbPath, options) == BackfillOutcome::Complete;
        return;
    }
    if (m_backfill) return;
    m_ftsReady = false;
    m_backfill = std::make_unique<OfflineBackfillThread>(m_dbPath, m_ftsAvailable);
    connect(m_backfill.get(), &QThread::finished, this, &ZaloOfflineStore::onBackfillFinished, Qt::QueuedConnection);
    m_backfill->start();
}

void ZaloOfflineStore::retireBackfill() {
    if (!m_backfill) return;
    m_backfill->requestStop();
    m_backfill->wait();
    m_backfill.reset();
}

void ZaloOfflineStore::onBackfillFinished() {
    if (!m_backfill) return;
    const BackfillOutcome outcome = m_backfill->outcome();
    retireBackfill();
    m_ftsReady = m_ftsAvailable && outcome == BackfillOutcome::Complete;
}

void ZaloOfflineStore::maintenance() {
    if (!m_db.isOpen()) return;
    Db::Query q(m_db);
    q.exec(QStringLiteral("PRAGMA optimize;"));
    q.exec(QStringLiteral("PRAGMA incremental_vacuum;"));
}

void ZaloOfflineStore::shrinkMemory() {
    if (!m_db.isOpen()) return;
    m_db.releaseMemory();
    Db::Query q(m_db);
    q.exec(QStringLiteral("PRAGMA shrink_memory;"));
}

QString ZaloOfflineStore::pragmaForTesting(const QString& name) const {
    if (!m_db.isOpen()) return {};
    Db::Query q(m_db);
    return q.exec(QStringLiteral("PRAGMA %1;").arg(name)) && q.next() ? q.textAt(0) : QString();
}

QString ZaloOfflineStore::ownerUid() const {
    if (!m_db.isOpen()) return {};
    if (m_ownerUidLoaded) return m_ownerUid;
    Db::Query q(m_db);
    q.prepare(QStringLiteral("SELECT value FROM meta WHERE key = 'owner_uid';"));
    m_ownerUid = q.exec() && q.next() ? q.textAt(0) : QString();
    m_ownerUidLoaded = true;
    return m_ownerUid;
}

bool ZaloOfflineStore::bindOwner(const QString& uid) {
    if (!m_db.isOpen() || uid.isEmpty()) return false;
    const QString current = ownerUid();
    if (current == uid) return false;
    clearCache();
    Db::Query q(m_db);
    q.prepare(QStringLiteral("INSERT OR REPLACE INTO meta (key, value) VALUES ('owner_uid', :uid);"));
    q.bindValue(QStringLiteral(":uid"), uid);
    q.exec();
    m_ownerUid = uid;
    m_ownerUidLoaded = true;
    return !current.isEmpty();
}

QSet<QString> ZaloOfflineStore::existingMessageIds(const QStringList& ids) {
    constexpr int kChunk = 500;
    QSet<QString> found;
    if (!m_db.isOpen()) return found;
    for (int start = 0; start < ids.size(); start += kChunk) {
        const QStringList chunk = ids.mid(start, kChunk);
        QStringList marks;
        marks.reserve(chunk.size());
        for (int i = 0; i < chunk.size(); ++i) marks.append(QStringLiteral("?"));
        Db::Query q(m_db);
        q.prepare(QStringLiteral("SELECT id FROM messages WHERE id IN (%1);").arg(marks.join(QLatin1Char(','))));
        for (const QString& id : chunk) q.addBindValue(id);
        if (!q.exec()) continue;
        while (q.next()) found.insert(q.textAt(0));
    }
    return found;
}

QHash<QString, qint64> ZaloOfflineStore::syncCheckpoints() {
    QHash<QString, qint64> out;
    if (!m_db.isOpen()) return out;
    Db::Query q(m_db);
    if (!q.exec(QStringLiteral("SELECT partition, synced_to FROM sync_checkpoints;"))) return out;
    while (q.next()) out.insert(q.textAt(0), q.int64At(1));
    return out;
}

bool ZaloOfflineStore::saveSyncCheckpoints(const QHash<QString, qint64>& checkpoints) {
    if (!m_db.isOpen()) return false;
    beginBatch();
    Db::Query q(m_db);
    q.prepare(QStringLiteral("INSERT INTO sync_checkpoints (partition, synced_to) VALUES (:partition, :ts) "
              "ON CONFLICT(partition) DO UPDATE SET synced_to = MAX(synced_to, excluded.synced_to);"));
    bool ok = true;
    for (auto it = checkpoints.cbegin(); it != checkpoints.cend(); ++it) {
        if (it.key().isEmpty() || it.value() <= 0) continue;
        q.bindValue(QStringLiteral(":partition"), it.key());
        q.bindValue(QStringLiteral(":ts"), it.value());
        ok = q.exec() && ok;
    }
    endBatch();
    return ok;
}

void ZaloOfflineStore::clearCache() {
    if (!m_db.isOpen()) return;
    resetCachedQueries();
    if (m_batchDepth > 0) {
        m_db.commit();
        m_batchDepth = 0;
    }
    m_ownerUid.clear();
    m_ownerUidLoaded = true;
    const bool atomic = beginWriteTransaction();
    Db::Query q(m_db);
    for (const char* table : {"messages", "reactions", "reaction_events", "unread_reactions", "conversations", "profiles",
                              "read_points", "sync_checkpoints", "message_tombstones"}) {
        q.exec(QStringLiteral("DELETE FROM %1;").arg(QLatin1String(table)));
    }
    q.exec(QStringLiteral("DELETE FROM meta WHERE key NOT IN "
           "('fts_version', 'ttl_version', 'media_label_cleanup', 'dedup_cli_version', 'raw_codec', "
           "'recall_scrub_version', 'ts_index_version', 'unseen_index_version');"));
    if (atomic && !m_db.commit()) m_db.rollback();
}

QHash<QString, QString> ZaloOfflineStore::loadReadPoints() {
    QHash<QString, QString> points;
    if (!m_db.isOpen()) return points;
    Db::Query q(m_db);
    if (!q.exec(QStringLiteral("SELECT conv_id, msg_id FROM read_points;"))) return points;
    while (q.next()) points.insert(q.textAt(0), q.textAt(1));
    return points;
}

bool ZaloOfflineStore::saveReadPoint(const QString& convId, const QString& msgId) {
    if (!m_db.isOpen() || convId.isEmpty() || msgId.isEmpty()) return false;
    Db::Query q(m_db);
    q.prepare(QStringLiteral("INSERT OR REPLACE INTO read_points (conv_id, msg_id) VALUES (:c, :m);"));
    q.bindValue(QStringLiteral(":c"), convId);
    q.bindValue(QStringLiteral(":m"), msgId);
    return q.exec();
}

bool ZaloOfflineStore::saveConversation(const Models::ConversationItem& item) {
    if (!m_db.isOpen() || item.id.isEmpty()) return false;
    Db::cached(m_saveConversationQuery, m_db, QStringLiteral(
        "INSERT OR REPLACE INTO conversations (id, name, last_message, timestamp_str, unread_count, is_online, "
        "is_pinned, avatar_url, category, sender_prefix, last_ts, is_group, is_muted, member_count) "
        "VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10, ?11, ?12, ?13, ?14);"));
    Db::Query& q = *m_saveConversationQuery;
    bindNullableText(q, 1, item.id);
    bindNullableText(q, 2, item.name);
    bindNullableText(q, 3, item.lastMessage);
    bindNullableText(q, 4, item.timestampStr);
    q.bindInt64(5, item.unreadCount);
    q.bindInt64(6, 0);
    q.bindInt64(7, item.isPinned ? 1 : 0);
    bindNullableText(q, 8, item.avatarUrl);
    bindNullableText(q, 9, item.category);
    bindNullableText(q, 10, item.senderPrefix);
    q.bindInt64(11, item.lastTs);
    q.bindInt64(12, item.isGroup ? 1 : 0);
    q.bindInt64(13, item.isMuted ? 1 : 0);
    q.bindInt64(14, item.memberCount);
    return q.exec();
}

QVector<Models::ConversationItem> ZaloOfflineStore::loadConversations() {
    QVector<Models::ConversationItem> list;
    if (!m_db.isOpen()) return list;

    Db::Query q(m_db);
    q.exec(QStringLiteral("SELECT id, name, last_message, timestamp_str, unread_count, is_pinned, avatar_url, category, "
                          "sender_prefix, last_ts, is_group, is_muted, member_count FROM conversations "
                          "ORDER BY is_pinned DESC, last_ts DESC;"));
    while (q.next()) {
        Models::ConversationItem item;
        item.id = q.textAt(0);
        item.name = q.textAt(1);
        item.lastMessage = q.textAt(2);
        item.timestampStr = q.textAt(3);
        item.unreadCount = static_cast<int>(q.int64At(4));
        item.isPinned = static_cast<int>(q.int64At(5)) == 1;
        item.avatarUrl = q.textAt(6);
        item.category = q.textAt(7);
        if (item.category.isEmpty()) item.category = QStringLiteral("priority");
        item.senderPrefix = q.textAt(8);
        item.lastTs = q.int64At(9);
        item.isGroup = static_cast<int>(q.int64At(10)) == 1;
        item.isMuted = static_cast<int>(q.int64At(11)) == 1;
        item.memberCount = static_cast<int>(q.int64At(12));
        list.append(item);
    }
    return list;
}

QString ZaloOfflineStore::metaValue(const QString& key) const {
    if (!m_db.isOpen()) return {};
    Db::Query m(m_db);
    m.prepare(QStringLiteral("SELECT value FROM meta WHERE key = :k;"));
    m.bindValue(QStringLiteral(":k"), key);
    return (m.exec() && m.next()) ? m.textAt(0) : QString();
}

void ZaloOfflineStore::setMetaValue(const QString& key, const QString& value) {
    if (!m_db.isOpen()) return;
    Db::Query m(m_db);
    m.prepare(QStringLiteral("INSERT INTO meta (key, value) VALUES (:k, :v) ON CONFLICT(key) DO UPDATE SET value = excluded.value;"));
    m.bindValue(QStringLiteral(":k"), key);
    m.bindValue(QStringLiteral(":v"), value);
    m.exec();
    if (key == QLatin1String("owner_uid")) {
        m_ownerUid = value;
        m_ownerUidLoaded = true;
    }
}

bool ZaloOfflineStore::saveProfile(const CachedProfile& p) {
    if (!m_db.isOpen() || p.id.isEmpty()) return false;
    Db::cached(m_saveProfileQuery, m_db, QStringLiteral(
        "INSERT OR REPLACE INTO profiles (id, name, avatar, is_group, member_count, is_friend, is_oa) "
        "VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7);"));
    Db::Query& q = *m_saveProfileQuery;
    bindNullableText(q, 1, p.id);
    bindNullableText(q, 2, p.name);
    bindNullableText(q, 3, p.avatar);
    q.bindInt64(4, p.isGroup ? 1 : 0);
    q.bindInt64(5, p.memberCount);
    q.bindInt64(6, p.isFriend ? 1 : 0);
    q.bindInt64(7, p.isOfficial ? 1 : 0);
    return q.exec();
}

QVector<ZaloOfflineStore::CachedProfile> ZaloOfflineStore::loadProfiles() {
    QVector<CachedProfile> list;
    if (!m_db.isOpen()) return list;
    Db::Query q(m_db);
    q.exec(QStringLiteral("SELECT id, name, avatar, is_group, member_count, is_friend, is_oa FROM profiles;"));
    while (q.next()) {
        list.append({q.textAt(0), q.textAt(1), q.textAt(2), static_cast<int>(q.int64At(3)) == 1,
                     static_cast<int>(q.int64At(4)), static_cast<int>(q.int64At(5)) == 1, static_cast<int>(q.int64At(6)) == 1});
    }
    return list;
}

bool ZaloOfflineStore::beginBatch() {
    if (!m_db.isOpen()) return false;
    if (m_batchDepth == 0 && !beginWriteTransaction()) return false;
    ++m_batchDepth;
    return true;
}

bool ZaloOfflineStore::endBatch() {
    if (!m_db.isOpen() || m_batchDepth <= 0) return false;
    if (--m_batchDepth > 0 || m_db.commit()) return true;
    m_db.rollback();
    return false;
}

void ZaloOfflineStore::setOfflineActive(bool active) {
    const QString state = active ? QStringLiteral("DISCONNECTED") : QStringLiteral("CONNECTED");
    if (m_isOfflineActive != active) {
        m_isOfflineActive = active;
        emit offlineStateChanged(m_isOfflineActive);
    }
    if (m_syncState != state) {
        m_syncState = state;
        emit syncStateChanged(m_syncState);
    }
}

void ZaloOfflineStore::startSyncRecovery() {
    m_syncState = "CHECKING";
    emit syncStateChanged(m_syncState);
}

}

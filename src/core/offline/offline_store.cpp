#include "offline_store.h"

#include "offline_backfill.h"
#include "search_query.h"
#include "../models/text_fold.h"
#include "../network/json_view.h"
#include "../network/url_policy.h"
#include "../db/sqlite_db.h"

#include <openssl/evp.h>
#include <openssl/rand.h>
#include <openssl/sha.h>
#include <QDateTime>
#include <QFileInfo>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonArray>
#include <QSaveFile>
#include <QSet>
#include <optional>
#include <memory>
#include <zstd.h>
#include <QStandardPaths>
#include <QUrl>
#include <QScopeGuard>
#include <QDebug>
#include <QtEndian>

namespace Zalos::Core::Offline {
static qint64 messageTsOn(const Db::Database& db, const QString& msgId, QString* convId);
static int countMessagesBetweenOn(const Db::Database& db, const QString& convId, qint64 fromTs, qint64 toTs);
static int countIncomingAfterOn(const Db::Database& db, const QString& convId, qulonglong readPoint);
static QVector<Models::MessageItem> loadMessagesOn(const Db::Database& db, const QString& convId, QHash<QString, QJsonObject>* raws,
                                                   int limit, qint64 beforeTs);

ZaloOfflineStore::ZaloOfflineStore(QObject* parent)
    : QObject(parent) {
    initializeDatabase();
}

ZaloOfflineStore::ZaloOfflineStore(const QString& databasePath, QObject* parent)
    : QObject(parent) {
    m_inlineBackfill = true;
    if (!databasePath.isEmpty()) initializeDatabase(databasePath);
}

ZaloOfflineStore::~ZaloOfflineStore() {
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
void bindNullableText(Db::Query& q, int index, const QString& value) {
    q.bindText(index, value);
}

void bindNullableBlob(Db::Query& q, int index, const QByteArray& value) {
    q.bindBlob(index, value);
}

void bindVariantAt(Db::Query& q, int position, const QVariant& value) {
    const int index = position + 1;
    if (value.isNull()) {
        q.bindNull(index);
        return;
    }
    switch (value.typeId()) {
    case QMetaType::Bool:
        q.bindInt64(index, value.toBool() ? 1 : 0);
        return;
    case QMetaType::Int:
    case QMetaType::UInt:
    case QMetaType::LongLong:
    case QMetaType::ULongLong:
        q.bindInt64(index, value.toLongLong());
        return;
    case QMetaType::Double:
        q.bindDouble(index, value.toDouble());
        return;
    case QMetaType::QByteArray:
        bindNullableBlob(q, index, value.toByteArray());
        return;
    default:
        bindNullableText(q, index, value.toString());
        return;
    }
}

class BatchScope {
public:
    explicit BatchScope(ZaloOfflineStore* store) : m_store(store), m_began(store->beginBatch()) {}
    ~BatchScope() {
        if (m_began) m_store->endBatch();
    }
    BatchScope(const BatchScope&) = delete;
    BatchScope& operator=(const BatchScope&) = delete;

private:
    ZaloOfflineStore* m_store;
    bool m_began;
};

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

constexpr int kMaxTombstones = 10000;

void ensureTombstoneSchema(const Db::Database& db) {
    Db::Query q(db);
    q.exec(QStringLiteral("CREATE TABLE IF NOT EXISTS message_tombstones ("
           "conv_id TEXT NOT NULL, msg_id TEXT NOT NULL, kind TEXT NOT NULL, actor TEXT NOT NULL DEFAULT '', "
           "text TEXT NOT NULL DEFAULT '', ts INTEGER NOT NULL DEFAULT 0, PRIMARY KEY (conv_id, msg_id));"));
    q.exec(QStringLiteral("CREATE INDEX IF NOT EXISTS idx_message_tombstones_ts ON message_tombstones(ts);"));
}

void pruneTombstones(const Db::Database& db) {
    Db::Query q(db);
    q.prepare(QStringLiteral("DELETE FROM message_tombstones WHERE rowid IN (SELECT rowid FROM message_tombstones "
              "ORDER BY ts DESC LIMIT -1 OFFSET :cap);"));
    q.bindValue(QStringLiteral(":cap"), kMaxTombstones);
    q.exec();
}

bool snapshotHasTable(const Db::Database& db, const QString& table) {
    Db::Query q(db);
    q.prepare(QStringLiteral("SELECT COUNT(*) FROM imp.sqlite_master WHERE type = 'table' AND name = :name;"));
    q.bindValue(QStringLiteral(":name"), table);
    return q.exec() && q.next() && static_cast<int>(q.int64At(0)) > 0;
}

bool snapshotHasColumn(const Db::Database& db, const QString& table, const QString& column) {
    Db::Query info(db);
    if (!info.exec(QStringLiteral("PRAGMA imp.table_info(%1);").arg(table))) return false;
    while (info.next()) {
        if (info.textAt(1) == column) return true;
    }
    return false;
}

QStringList mergeSeenUids(const QStringList& existing, const QStringList& incoming) {
    QStringList merged;
    QSet<QString> seen;
    const auto appendUnique = [&](const QStringList& list) {
        for (const QString& raw : list) {
            const QString uid = raw.trimmed();
            if (uid.isEmpty() || uid == QLatin1String("0") || seen.contains(uid)) continue;
            seen.insert(uid);
            merged.append(uid);
        }
    };
    appendUnique(existing);
    appendUnique(incoming);
    return merged;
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
    q.exec(QStringLiteral("PRAGMA busy_timeout=5000;"));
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

QJsonObject ZaloOfflineStore::recalledRaw(const QJsonObject& raw) {
    static const QLatin1String keys[] = {QLatin1String("msgId"), QLatin1String("cliMsgId"), QLatin1String("globalMsgId"),
                                         QLatin1String("uidFrom"), QLatin1String("idTo"), QLatin1String("ts"),
                                         QLatin1String("msgType")};
    QJsonObject out;
    for (const QLatin1String& key : keys) {
        const QJsonValue value = raw.value(key);
        if (!value.isUndefined() && !value.isNull()) out.insert(key, value);
    }
    return out;
}

void ZaloOfflineStore::scrubRecalled(const QString& msgId) {
    if (!m_db.isOpen() || msgId.isEmpty()) return;
    Db::Query r(m_db);
    r.prepare(QStringLiteral("SELECT raw FROM messages WHERE id = :id AND is_recalled = 1;"));
    r.bindValue(QStringLiteral(":id"), msgId);
    if (!r.exec() || !r.next()) return;
    const QByteArray scrubbed = encodeRaw(recalledRaw(decodeRaw(r.value(0))));
    r.finish();
    Db::Query w(m_db);
    w.prepare(QStringLiteral("UPDATE messages SET raw = :raw, href = '', file_size = 0 WHERE id = :id;"));
    w.bindValue(QStringLiteral(":raw"), scrubbed.isEmpty() ? QVariant(QString()) : QVariant(scrubbed));
    w.bindValue(QStringLiteral(":id"), msgId);
    w.exec();
}

namespace {
struct ZstdContexts {
    ZSTD_CCtx* cctx = ZSTD_createCCtx();
    ZSTD_DCtx* dctx = ZSTD_createDCtx();
    ZstdContexts() = default;
    ZstdContexts(const ZstdContexts&) = delete;
    ZstdContexts& operator=(const ZstdContexts&) = delete;
    ~ZstdContexts() {
        ZSTD_freeCCtx(cctx);
        ZSTD_freeDCtx(dctx);
    }
};

ZstdContexts& zstdContexts() {
    thread_local ZstdContexts contexts;
    return contexts;
}
}

QByteArray ZaloOfflineStore::encodeRaw(const QJsonObject& raw) {
    if (raw.isEmpty()) return {};
    const QByteArray json = QJsonDocument(raw).toJson(QJsonDocument::Compact);
    const size_t bound = ZSTD_compressBound(static_cast<size_t>(json.size()));
    QByteArray out(static_cast<qsizetype>(bound), Qt::Uninitialized);
    ZSTD_CCtx* cctx = zstdContexts().cctx;
    if (!cctx) return {};
    const size_t written =
        ZSTD_compressCCtx(cctx, out.data(), bound, json.constData(), static_cast<size_t>(json.size()), 3);
    if (ZSTD_isError(written)) return {};
    out.resize(static_cast<qsizetype>(written));
    return out;
}

QJsonObject ZaloOfflineStore::decodeRaw(const QVariant& stored) {
    if (!stored.isValid() || stored.isNull()) return {};
    QByteArray bytes;
    if (stored.typeId() == QMetaType::QByteArray) {
        bytes = stored.toByteArray();
        if (!bytes.isEmpty() && bytes.at(0) != '{') {
            if (bytes.size() < 4) return {};
            const auto b0 = static_cast<unsigned char>(bytes.at(0));
            const auto b1 = static_cast<unsigned char>(bytes.at(1));
            const auto b2 = static_cast<unsigned char>(bytes.at(2));
            const auto b3 = static_cast<unsigned char>(bytes.at(3));
            if (b0 == 0x28 && b1 == 0xB5 && b2 == 0x2F && b3 == 0xFD) {
                constexpr unsigned long long kMaxRawSize = 16ULL * 1024ULL * 1024ULL;
                const unsigned long long contentSize =
                    ZSTD_getFrameContentSize(bytes.constData(), static_cast<size_t>(bytes.size()));
                if (contentSize == ZSTD_CONTENTSIZE_ERROR) return {};
                if (contentSize != ZSTD_CONTENTSIZE_UNKNOWN) {
                    if (contentSize == 0 || contentSize > kMaxRawSize) return {};
                    QByteArray decompressed(static_cast<qsizetype>(contentSize), Qt::Uninitialized);
                    ZSTD_DCtx* dctx = zstdContexts().dctx;
                    if (!dctx) return {};
                    const size_t res = ZSTD_decompressDCtx(dctx, decompressed.data(), static_cast<size_t>(contentSize),
                                                           bytes.constData(), static_cast<size_t>(bytes.size()));
                    if (ZSTD_isError(res)) return {};
                    decompressed.resize(static_cast<qsizetype>(res));
                    bytes = std::move(decompressed);
                } else {
                    std::unique_ptr<ZSTD_DStream, decltype(&ZSTD_freeDStream)> stream(ZSTD_createDStream(),
                                                                                      &ZSTD_freeDStream);
                    if (!stream) return {};
                    ZSTD_DCtx_setParameter(stream.get(), ZSTD_d_windowLogMax, 24);
                    ZSTD_inBuffer in{bytes.constData(), static_cast<size_t>(bytes.size()), 0};
                    const unsigned long long initial =
                        qMax<unsigned long long>(static_cast<unsigned long long>(bytes.size()) * 4ULL, 4096ULL);
                    QByteArray decompressed(static_cast<qsizetype>(qMin<unsigned long long>(initial, kMaxRawSize)),
                                            Qt::Uninitialized);
                    size_t produced = 0;
                    size_t remaining = 1;
                    while (remaining != 0 || in.pos < in.size) {
                        if (produced == static_cast<size_t>(decompressed.size())) {
                            if (static_cast<unsigned long long>(decompressed.size()) >= kMaxRawSize) return {};
                            decompressed.resize(static_cast<qsizetype>(qMin<unsigned long long>(
                                static_cast<unsigned long long>(decompressed.size()) * 2ULL, kMaxRawSize)));
                        }
                        ZSTD_outBuffer outBuf{decompressed.data(), static_cast<size_t>(decompressed.size()), produced};
                        const size_t inBefore = in.pos;
                        remaining = ZSTD_decompressStream(stream.get(), &outBuf, &in);
                        if (ZSTD_isError(remaining)) return {};
                        const bool progressed = outBuf.pos != produced || in.pos != inBefore;
                        produced = outBuf.pos;
                        if (!progressed &&
                            ((in.pos == in.size && remaining != 0) ||
                             (in.pos < in.size && produced < static_cast<size_t>(decompressed.size())))) {
                            return {};
                        }
                    }
                    decompressed.resize(static_cast<qsizetype>(produced));
                    bytes = std::move(decompressed);
                }
            } else {
                const quint32 expectedSize = qFromBigEndian<quint32>(bytes.constData());
                if (expectedSize > 16u * 1024u * 1024u) return {};
                bytes = qUncompress(bytes);
            }
        }
    } else {
        bytes = stored.toString().toUtf8();
    }
    return bytes.isEmpty() ? QJsonObject() : QJsonDocument::fromJson(bytes).object();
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

void ZaloOfflineStore::indexMessage(const QString& msgId, const Models::MessageItem& item, qint64 newRowid) {
    if (!m_ftsAvailable) return;
    if (newRowid > 0) {
        if (item.isRecalled || item.text.trimmed().isEmpty() || item.messageType == QLatin1String("system")) return;
        Db::cached(m_ftsInsertQuery, m_db, QStringLiteral("INSERT INTO messages_fts (rowid, body) VALUES (?1, ?2);"));
        m_ftsInsertQuery->bindInt64(1, newRowid);
        bindNullableText(*m_ftsInsertQuery, 2, Models::foldForSearch(item.text));
        if (m_ftsInsertQuery->exec()) return;
    }
    Db::cached(m_ftsRowidQuery, m_db, QStringLiteral("SELECT rowid, is_recalled FROM messages WHERE id = ?1;"));
    bindNullableText(*m_ftsRowidQuery, 1, msgId);
    if (!m_ftsRowidQuery->exec() || !m_ftsRowidQuery->next()) {
        m_ftsRowidQuery->finish();
        return;
    }
    const qint64 rowid = m_ftsRowidQuery->int64At(0);
    const bool recalled = item.isRecalled || m_ftsRowidQuery->int64At(1) == 1;
    m_ftsRowidQuery->finish();

    const bool shouldIndex = !(recalled || item.text.trimmed().isEmpty() || item.messageType == QLatin1String("system"));
    const QString body = shouldIndex ? Models::foldForSearch(item.text) : QString();

    Db::cached(m_ftsCheckQuery, m_db, QStringLiteral("SELECT body FROM messages_fts WHERE rowid = ?1 LIMIT 1;"));
    m_ftsCheckQuery->bindInt64(1, rowid);
    const bool hasExisting = m_ftsCheckQuery->exec() && m_ftsCheckQuery->next();
    const QString existingBody = hasExisting ? m_ftsCheckQuery->textAt(0) : QString();
    m_ftsCheckQuery->finish();

    if (hasExisting && shouldIndex && existingBody == body) return;
    if (!hasExisting && !shouldIndex) return;

    if (hasExisting) {
        Db::cached(m_ftsDeleteQuery, m_db, QStringLiteral("DELETE FROM messages_fts WHERE rowid = ?1;"));
        m_ftsDeleteQuery->bindInt64(1, rowid);
        m_ftsDeleteQuery->exec();
    }
    if (!shouldIndex) return;

    Db::cached(m_ftsInsertQuery, m_db, QStringLiteral("INSERT INTO messages_fts (rowid, body) VALUES (?1, ?2);"));
    m_ftsInsertQuery->bindInt64(1, rowid);
    bindNullableText(*m_ftsInsertQuery, 2, body);
    m_ftsInsertQuery->exec();
}

QString ZaloOfflineStore::ftsQuery(const QString& input) {
    const QString folded = Models::foldForSearch(input);
    QStringList terms;
    QString word;
    auto flush = [&]() {
        if (!word.isEmpty()) terms << QStringLiteral("\"%1\"*").arg(word);
        word.clear();
    };
    for (const QChar c : folded) {
        if (c.isLetterOrNumber()) word.append(c);
        else flush();
    }
    flush();
    return terms.join(QLatin1Char(' '));
}

namespace {

struct SearchFilterSql {
    QString sql;
    QVector<QPair<QString, QVariant>> binds;
    bool impossible{false};
};

QStringList valuesMatching(const Db::Database& db, const QString& sql, const QString& needle) {
    QStringList out;
    const QString folded = Models::foldForSearch(needle);
    Db::Query q(db);
    if (!q.exec(sql)) return out;
    while (q.next()) {
        if (Models::foldForSearch(q.textAt(1)).contains(folded)) out << q.textAt(0);
    }
    return out;
}

void addInClause(SearchFilterSql& filter, const QString& column, const QStringList& values) {
    QStringList names;
    for (const QString& value : values) {
        const QString name = QStringLiteral(":f%1").arg(filter.binds.size());
        names << name;
        filter.binds.append({name, value});
    }
    filter.sql += QStringLiteral(" AND %1 IN (%2)").arg(column, names.join(QLatin1Char(',')));
}

SearchFilterSql buildSearchFilter(const Db::Database& db, const SearchQuery& parsed, const QString& convId) {
    SearchFilterSql filter;
    if (!convId.isEmpty()) {
        filter.sql += QStringLiteral(" AND m.conv_id = :conv");
        filter.binds.append({QStringLiteral(":conv"), convId});
    }
    if (!parsed.conversation.isEmpty()) {
        const QStringList ids = valuesMatching(db, QStringLiteral("SELECT id, name FROM conversations;"), parsed.conversation);
        if (ids.isEmpty()) filter.impossible = true;
        else addInClause(filter, QStringLiteral("m.conv_id"), ids);
    }
    if (!parsed.sender.isEmpty()) {
        const QStringList names = valuesMatching(
            db, QStringLiteral("SELECT sender_name, sender_name FROM messages WHERE sender_name <> '' GROUP BY sender_name;"),
            parsed.sender);
        if (names.isEmpty()) filter.impossible = true;
        else addInClause(filter, QStringLiteral("m.sender_name"), names);
    }
    if (parsed.kind == QLatin1String("link")) {
        filter.sql += QStringLiteral(" AND (m.message_type = 'link' OR m.text LIKE '%://%')");
    } else if (!parsed.kind.isEmpty()) {
        filter.sql += QStringLiteral(" AND m.message_type = :kind");
        filter.binds.append({QStringLiteral(":kind"), parsed.kind});
    }
    if (parsed.after.isValid()) {
        filter.sql += QStringLiteral(" AND m.ts >= :afterTs");
        filter.binds.append({QStringLiteral(":afterTs"), QDateTime(parsed.after, QTime(0, 0)).toMSecsSinceEpoch()});
    }
    if (parsed.before.isValid()) {
        filter.sql += QStringLiteral(" AND m.ts < :beforeTs");
        filter.binds.append({QStringLiteral(":beforeTs"), QDateTime(parsed.before, QTime(0, 0)).toMSecsSinceEpoch()});
    }
    return filter;
}

ZaloOfflineStore::SearchHit hitFrom(const Db::Query& q) {
    ZaloOfflineStore::SearchHit hit;
    hit.msgId = q.textAt(0);
    hit.convId = q.textAt(1);
    hit.senderName = q.textAt(2);
    hit.text = q.textAt(3);
    hit.ts = q.int64At(4);
    hit.senderId = q.textAt(5);
    hit.senderAvatar = q.textAt(6);
    hit.isMine = q.int64At(7) != 0;
    hit.messageType = q.textAt(8);
    return hit;
}

void bindFilter(Db::Query& q, const SearchFilterSql& filter) {
    for (const auto& bind : filter.binds) q.bindValue(bind.first, bind.second);
}

}

QVector<ZaloOfflineStore::SearchHit> ZaloOfflineStore::searchMessages(const QString& query, const QString& convId,
                                                                      int limit) const {
    if (!m_db.isOpen()) return {};
    return searchMessagesOn(m_db, query, convId, limit, ftsReady());
}

namespace {

constexpr int kDeleteChunkRows = 500;

class WorkerConnection {
public:
    WorkerConnection(const QString& dbPath, bool writable) {
        if (dbPath.isEmpty() || !QFileInfo::exists(dbPath)) return;
        m_db = Db::Database::open(dbPath, Db::OpenMode::ReadWriteCreate);
        if (!m_db.isOpen()) return;
        Db::Query pragmas(m_db);
        pragmas.exec(QStringLiteral("PRAGMA busy_timeout=5000;"));
        if (!writable) pragmas.exec(QStringLiteral("PRAGMA query_only=ON;"));
    }
    WorkerConnection(const WorkerConnection&) = delete;
    WorkerConnection& operator=(const WorkerConnection&) = delete;

    Db::Database& db() { return m_db; }

private:
    Db::Database m_db;
};

bool endSavepoint(const Db::Database& db, const char* name, bool ok) {
    Db::Query end(db);
    if (ok) return end.exec(QStringLiteral("RELEASE %1;").arg(QLatin1String(name)));
    end.exec(QStringLiteral("ROLLBACK TO %1;").arg(QLatin1String(name)));
    end.exec(QStringLiteral("RELEASE %1;").arg(QLatin1String(name)));
    return false;
}

bool deleteMessagesChunked(const Db::Database& db, const QString& convId, const QString& lastMsgId) {
    const bool bounded = !lastMsgId.isEmpty();
    if (bounded) {
        bool numeric = false;
        lastMsgId.toLongLong(&numeric);
        if (!numeric) return false;
    }
    const QString bound = bounded
        ? QStringLiteral(" AND id NOT GLOB '*[^0-9]*' AND length(id) > 0 AND CAST(id AS INTEGER) <= CAST(:last AS INTEGER)")
        : QString();
    const QString selectSql = QStringLiteral("SELECT rowid, id FROM messages WHERE conv_id = :conv%1 LIMIT %2;")
                                  .arg(bound).arg(kDeleteChunkRows);
    for (;;) {
        QVector<std::pair<qint64, QString>> batch;
        {
            Db::Query read(db);
            if (!read.prepare(selectSql)) return false;
            read.bindValue(QStringLiteral(":conv"), convId);
            if (bounded) read.bindValue(QStringLiteral(":last"), lastMsgId);
            if (!read.exec()) return false;
            while (read.next()) batch.append({read.int64At(0), read.textAt(1)});
        }
        if (batch.isEmpty()) return true;
        Db::Query savepoint(db);
        if (!savepoint.exec(QStringLiteral("SAVEPOINT offline_delete_chunk;"))) return false;
        bool ok = true;
        {
            Db::Query reactions(db);
            Db::Query unread(db);
            Db::Query remove(db);
            ok = reactions.prepare(QStringLiteral("DELETE FROM reaction_events WHERE msg_id = :id;"))
                 && unread.prepare(QStringLiteral("DELETE FROM unread_reactions WHERE conv_id = :conv AND msg_id = :id;"))
                 && remove.prepare(QStringLiteral("DELETE FROM messages WHERE rowid = :rowid;"));
            for (const auto& [rowid, id] : batch) {
                if (!ok) break;
                reactions.bindValue(QStringLiteral(":id"), id);
                ok = reactions.exec();
                if (!ok) break;
                unread.bindValue(QStringLiteral(":conv"), convId);
                unread.bindValue(QStringLiteral(":id"), id);
                ok = unread.exec();
                if (!ok) break;
                remove.bindValue(QStringLiteral(":rowid"), rowid);
                ok = remove.exec();
            }
        }
        if (!endSavepoint(db, "offline_delete_chunk", ok)) return false;
    }
}

bool deleteConversationRows(const Db::Database& db, const QString& convId) {
    if (!deleteMessagesChunked(db, convId, QString())) return false;
    Db::Query savepoint(db);
    if (!savepoint.exec(QStringLiteral("SAVEPOINT offline_delete_conversation;"))) return false;
    bool ok = true;
    {
        Db::Query unread(db);
        ok = unread.prepare(QStringLiteral("DELETE FROM unread_reactions WHERE conv_id = :conv;"));
        if (ok) {
            unread.bindValue(QStringLiteral(":conv"), convId);
            ok = unread.exec();
        }
        Db::Query conversation(db);
        if (ok) ok = conversation.prepare(QStringLiteral("DELETE FROM conversations WHERE id = :id;"));
        if (ok) {
            conversation.bindValue(QStringLiteral(":id"), convId);
            ok = conversation.exec();
        }
    }
    return endSavepoint(db, "offline_delete_conversation", ok);
}

}

bool ZaloOfflineStore::deleteMessagesUpToAt(const QString& dbPath, const QString& convId, const QString& lastMsgId,
                                            bool wholeConversation) {
    if (convId.isEmpty()) return false;
    WorkerConnection conn(dbPath, true);
    if (!conn.db().isOpen()) return false;
    bool ok = deleteMessagesChunked(conn.db(), convId, lastMsgId);
    if (wholeConversation) ok = deleteConversationRows(conn.db(), convId) && ok;
    return ok;
}

bool ZaloOfflineStore::deleteConversationAt(const QString& dbPath, const QString& convId) {
    if (convId.isEmpty()) return false;
    WorkerConnection conn(dbPath, true);
    return conn.db().isOpen() && deleteConversationRows(conn.db(), convId);
}

ZaloOfflineStore::RevealPlan ZaloOfflineStore::planRevealAt(const QString& dbPath, const QString& convId, const QString& msgId,
                                                            qint64 oldest, int maxGap) {
    RevealPlan plan;
    WorkerConnection conn(dbPath, false);
    if (!conn.db().isOpen() || msgId.isEmpty()) return plan;
    QString owner;
    const qint64 ts = messageTsOn(conn.db(), msgId, &owner);
    if (ts <= 0 || owner != convId || oldest <= 0 || ts >= oldest) return plan;
    const int between = countMessagesBetweenOn(conn.db(), convId, ts, oldest);
    if (between > maxGap) {
        plan.outcome = RevealPlan::Outcome::TooFar;
        return plan;
    }
    plan.rows = loadMessagesOn(conn.db(), convId, &plan.raws, between + 20, oldest);
    plan.outcome = RevealPlan::Outcome::Ready;
    return plan;
}

QVector<int> ZaloOfflineStore::countIncomingAfterAt(const QString& dbPath, const QVector<QPair<QString, qulonglong>>& queries) {
    QVector<int> out(queries.size(), -1);
    WorkerConnection conn(dbPath, false);
    if (!conn.db().isOpen()) return out;
    for (int i = 0; i < queries.size(); ++i) out[i] = countIncomingAfterOn(conn.db(), queries[i].first, queries[i].second);
    return out;
}

QVector<ZaloOfflineStore::SearchHit> ZaloOfflineStore::searchMessagesAt(const QString& dbPath, const QString& query,
                                                                        const QString& convId, int limit, bool ftsUsable) {
    WorkerConnection conn(dbPath, false);
    if (!conn.db().isOpen()) return {};
    return searchMessagesOn(conn.db(), query, convId, limit, ftsUsable);
}

QVector<ZaloOfflineStore::SearchHit> ZaloOfflineStore::searchMessagesOn(const Db::Database& db, const QString& query,
                                                                        const QString& convId, int limit, bool ftsUsable) {
    QVector<SearchHit> hits;
    if (!db.isOpen()) return hits;
    const SearchQuery parsed = parseSearchQuery(query);
    const QString match = ftsQuery(parsed.text);
    if (match.isEmpty() && !parsed.hasFilters()) return hits;
    const SearchFilterSql filter = buildSearchFilter(db, parsed, convId);
    if (filter.impossible) return hits;
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    const QString columns = QStringLiteral("m.id, m.conv_id, m.sender_name, m.text, m.ts, m.sender_id, m.sender_avatar, m.is_mine, m.message_type");

    if (match.isEmpty()) {
        Db::Query q(db);
        q.prepare(QStringLiteral("SELECT %1 FROM messages m WHERE m.is_recalled = 0 AND m.message_type <> 'system' "
                                 "AND (m.expire_on = 0 OR m.expire_on > :now)%2 ORDER BY m.ts DESC LIMIT :limit;")
                      .arg(columns, filter.sql));
        q.bindValue(QStringLiteral(":now"), now);
        q.bindValue(QStringLiteral(":limit"), limit);
        bindFilter(q, filter);
        if (!q.exec()) return hits;
        while (q.next()) hits.append(hitFrom(q));
        return hits;
    }

    if (!ftsUsable) {
        const QStringList terms = Models::foldTerms(parsed.text);
        Db::Query s(db);
        s.prepare(QStringLiteral("SELECT %1 FROM messages m WHERE m.is_recalled = 0 AND m.message_type <> 'system' "
                                 "AND length(m.text) > 0 AND (m.expire_on = 0 OR m.expire_on > :now)%2 "
                                 "ORDER BY m.ts DESC LIMIT 20000;")
                      .arg(columns, filter.sql));
        s.bindValue(QStringLiteral(":now"), now);
        bindFilter(s, filter);
        if (!s.exec()) return hits;
        while (s.next() && hits.size() < limit) {
            SearchHit hit = hitFrom(s);
            if (!Models::containsAllTerms(Models::foldForSearch(hit.text), terms)) continue;
            hits.append(hit);
        }
        return hits;
    }

    Db::Query q(db);
    q.prepare(QStringLiteral("SELECT %1 FROM messages_fts f JOIN messages m ON m.rowid = f.rowid "
                             "WHERE messages_fts MATCH :match AND (m.expire_on = 0 OR m.expire_on > :now)%2 "
                             "ORDER BY m.ts DESC LIMIT :limit;")
                  .arg(columns, filter.sql));
    q.bindValue(QStringLiteral(":match"), match);
    q.bindValue(QStringLiteral(":now"), now);
    q.bindValue(QStringLiteral(":limit"), limit);
    bindFilter(q, filter);
    if (!q.exec()) return hits;
    while (q.next()) hits.append(hitFrom(q));
    return hits;
}

static qint64 messageTsOn(const Db::Database& db, const QString& msgId, QString* convId) {
    if (!db.isOpen() || msgId.isEmpty()) return 0;
    Db::Query q(db);
    q.prepare(QStringLiteral("SELECT ts, conv_id FROM messages WHERE id = :id LIMIT 1;"));
    q.bindValue(QStringLiteral(":id"), msgId);
    if (q.exec() && q.next()) {
        if (convId) *convId = q.textAt(1);
        return q.int64At(0);
    }
    q.prepare(QString::fromLatin1(ZaloOfflineStore::kSqlTsByCliId));
    q.bindValue(QStringLiteral(":cli"), msgId);
    if (!q.exec() || !q.next()) return 0;
    if (convId) *convId = q.textAt(1);
    return q.int64At(0);
}

qint64 ZaloOfflineStore::messageTs(const QString& msgId, QString* convId) const {
    return messageTsOn(m_db, msgId, convId);
}

QString ZaloOfflineStore::latestOwnMessageIdAtOrBefore(const QString& convId, qint64 ts) const {
    if (!m_db.isOpen() || convId.isEmpty() || ts <= 0) return {};
    Db::Query q(m_db);
    if (!q.prepare(QStringLiteral("SELECT id FROM messages WHERE conv_id = :conv AND is_mine = 1 AND ts > 0 AND ts <= :ts "
                   "AND id NOT LIKE 'local-%' ORDER BY ts DESC, rowid DESC LIMIT 1;"))) {
        return {};
    }
    q.bindValue(QStringLiteral(":conv"), convId);
    q.bindValue(QStringLiteral(":ts"), ts);
    return (q.exec() && q.next()) ? q.textAt(0) : QString();
}

static int countMessagesBetweenOn(const Db::Database& db, const QString& convId, qint64 fromTs, qint64 toTs) {
    if (!db.isOpen()) return 0;
    Db::Query q(db);
    q.prepare(QStringLiteral("SELECT count(*) FROM messages WHERE conv_id = :conv AND ts >= :from AND ts <= :to;"));
    q.bindValue(QStringLiteral(":conv"), convId);
    q.bindValue(QStringLiteral(":from"), fromTs);
    q.bindValue(QStringLiteral(":to"), toTs);
    return (q.exec() && q.next()) ? static_cast<int>(q.int64At(0)) : 0;
}

int ZaloOfflineStore::countMessagesBetween(const QString& convId, qint64 fromTs, qint64 toTs) const {
    return countMessagesBetweenOn(m_db, convId, fromTs, toTs);
}

bool ZaloOfflineStore::hasAnyMessages() const {
    if (!m_db.isOpen()) return false;
    Db::Query q(m_db);
    return q.exec(QStringLiteral("SELECT 1 FROM messages LIMIT 1;")) && q.next();
}

int ZaloOfflineStore::countMessagesUpTo(int limit) const {
    if (!m_db.isOpen() || limit <= 0) return 0;
    Db::Query q(m_db);
    if (!q.prepare(QStringLiteral("SELECT COUNT(*) FROM (SELECT 1 FROM messages LIMIT :limit);"))) return 0;
    q.bindValue(QStringLiteral(":limit"), limit);
    return q.exec() && q.next() ? static_cast<int>(q.int64At(0)) : 0;
}

bool ZaloOfflineStore::addReactionEvent(const QString& msgId, const QString& uid, const QString& icon,
                                         const QString& eventId, qint64 ts) {
    if (!m_db.isOpen() || msgId.isEmpty() || uid.isEmpty() || icon.isEmpty() || eventId.isEmpty()) return false;
    Db::Query& q = Db::cached(m_addReactionEventQuery, m_db, QStringLiteral("INSERT OR IGNORE INTO reaction_events (msg_id, uid, icon, event_id, ts) VALUES (:m, :u, :i, :e, :t);"));
    q.bindValue(QStringLiteral(":m"), msgId);
    q.bindValue(QStringLiteral(":u"), uid);
    q.bindValue(QStringLiteral(":i"), icon);
    q.bindValue(QStringLiteral(":e"), eventId);
    q.bindValue(QStringLiteral(":t"), ts);
    return q.exec() && q.numRowsAffected() > 0;
}

bool ZaloOfflineStore::removeReactionEvent(const QString& msgId, const QString& eventId) {
    if (!m_db.isOpen()) return false;
    Db::Query q(m_db);
    q.prepare(QStringLiteral("DELETE FROM reaction_events WHERE msg_id = :m AND event_id = :e;"));
    q.bindValue(QStringLiteral(":m"), msgId);
    q.bindValue(QStringLiteral(":e"), eventId);
    return q.exec();
}

bool ZaloOfflineStore::clearReactions(const QString& msgId, const QString& uid, qint64 clearTs) {
    if (!m_db.isOpen()) return false;
    Db::Query q(m_db);
    q.prepare(QStringLiteral("DELETE FROM reaction_events WHERE msg_id = :m AND uid = :u AND (:c <= 0 OR ts <= :c);"));
    q.bindValue(QStringLiteral(":m"), msgId);
    q.bindValue(QStringLiteral(":u"), uid);
    q.bindValue(QStringLiteral(":c"), clearTs);
    return q.exec();
}

QVector<ZaloOfflineStore::ReactionEvent> ZaloOfflineStore::reactionEventsOf(const QString& msgId) const {
    QVector<ReactionEvent> out;
    if (!m_db.isOpen() || msgId.isEmpty()) return out;
    Db::Query q(m_db);
    q.prepare(QStringLiteral("SELECT uid, icon, event_id, ts FROM reaction_events WHERE msg_id = :m ORDER BY ts, rowid;"));
    q.bindValue(QStringLiteral(":m"), msgId);
    if (q.exec()) {
        while (q.next()) out.append({q.textAt(0), q.textAt(1), q.textAt(2), q.int64At(3)});
    }
    return out;
}

bool ZaloOfflineStore::addUnreadReaction(const QString& convId, const QString& msgId, const QString& eventId,
                                         const QString& uid, const QString& icon, qint64 ts) {
    if (!m_db.isOpen() || convId.isEmpty() || msgId.isEmpty() || eventId.isEmpty()) return false;
    Db::Query& q = Db::cached(m_addUnreadReactionQuery, m_db, QStringLiteral("INSERT OR IGNORE INTO unread_reactions (conv_id, msg_id, event_id, uid, icon, ts) "
              "VALUES (:c, :m, :e, :u, :i, :t);"));
    q.bindValue(QStringLiteral(":c"), convId);
    q.bindValue(QStringLiteral(":m"), msgId);
    q.bindValue(QStringLiteral(":e"), eventId);
    q.bindValue(QStringLiteral(":u"), uid);
    q.bindValue(QStringLiteral(":i"), icon);
    q.bindValue(QStringLiteral(":t"), ts);
    return q.exec() && q.numRowsAffected() > 0;
}

bool ZaloOfflineStore::removeUnreadReactions(const QString& msgId, const QString& uid) {
    if (!m_db.isOpen() || msgId.isEmpty()) return false;
    Db::Query q(m_db);
    if (uid.isEmpty()) {
        q.prepare(QStringLiteral("DELETE FROM unread_reactions WHERE msg_id = :m;"));
    } else {
        q.prepare(QStringLiteral("DELETE FROM unread_reactions WHERE msg_id = :m AND uid = :u;"));
        q.bindValue(QStringLiteral(":u"), uid);
    }
    q.bindValue(QStringLiteral(":m"), msgId);
    return q.exec() && q.numRowsAffected() > 0;
}

QVector<ZaloOfflineStore::UnreadReaction> ZaloOfflineStore::unreadReactionsOf(const QString& convId) const {
    QVector<UnreadReaction> out;
    if (!m_db.isOpen() || convId.isEmpty()) return out;
    Db::Query q(m_db);
    q.prepare(QStringLiteral("SELECT u.msg_id, u.event_id, u.uid, u.icon, u.ts, COALESCE(m.ts, u.ts) AS msg_ts "
              "FROM unread_reactions u LEFT JOIN messages m ON m.id = u.msg_id "
              "WHERE u.conv_id = :c ORDER BY msg_ts ASC, u.ts ASC;"));
    q.bindValue(QStringLiteral(":c"), convId);
    if (q.exec()) {
        while (q.next()) {
            out.append({q.textAt(0), q.textAt(1), q.textAt(2), q.textAt(3),
                        q.int64At(4), q.int64At(5)});
        }
    }
    return out;
}

QVector<ZaloOfflineStore::UnreadReactionRow> ZaloOfflineStore::recentUnreadReactions(int limit) const {
    QVector<UnreadReactionRow> out;
    if (!m_db.isOpen() || limit <= 0) return out;
    Db::Query q(m_db);
    q.prepare(QStringLiteral("SELECT u.conv_id, u.msg_id, u.event_id, u.uid, u.icon, u.ts, COALESCE(m.ts, u.ts) AS msg_ts "
              "FROM unread_reactions u LEFT JOIN messages m ON m.id = u.msg_id "
              "ORDER BY u.ts DESC LIMIT :limit;"));
    q.bindValue(QStringLiteral(":limit"), limit);
    if (q.exec()) {
        while (q.next()) {
            out.append({q.textAt(0), {q.textAt(1), q.textAt(2), q.textAt(3), q.textAt(4), q.int64At(5), q.int64At(6)}});
        }
    }
    return out;
}

QVector<ZaloOfflineStore::MissedCallRow> ZaloOfflineStore::recentMissedCalls(int limit) const {
    QVector<MissedCallRow> out;
    if (!m_db.isOpen() || limit <= 0) return out;
    Db::Query q(m_db);
    q.prepare(QString::fromUtf8(kSqlRecentMissedCalls));
    q.bindValue(QStringLiteral(":limit"), limit);
    if (q.exec()) {
        while (q.next()) {
            out.append({q.textAt(0), q.textAt(1), q.textAt(2), q.textAt(3), q.textAt(4), q.int64At(5), q.int64At(6) != 0});
        }
    }
    return out;
}

int ZaloOfflineStore::isMineMessage(const QString& msgId) const {
    if (!m_db.isOpen() || msgId.isEmpty()) return -1;
    Db::Query& q = Db::cached(m_isMineMessageQuery, m_db, QStringLiteral("SELECT is_mine FROM messages WHERE id = :id;"));
    q.bindValue(QStringLiteral(":id"), msgId);
    if (!q.exec() || !q.next()) return -1;
    return static_cast<int>(q.int64At(0)) != 0 ? 1 : 0;
}

QString ZaloOfflineStore::resolveMessageIdByCliId(const QString& convId, const QString& cliMsgId) const {
    if (!m_db.isOpen() || cliMsgId.isEmpty() || cliMsgId == QLatin1String("0")) return {};
    Db::Query& q = convId.isEmpty()
        ? Db::cached(m_idByCliIdQuery, m_db, QString::fromLatin1(kSqlIdByCliId))
        : Db::cached(m_idByConvAndCliIdQuery, m_db, QString::fromLatin1(kSqlIdByConvAndCliId));
    if (!convId.isEmpty()) q.bindValue(QStringLiteral(":c"), convId);
    q.bindValue(QStringLiteral(":cli"), cliMsgId);
    if (!q.exec() || !q.next()) return {};
    return q.textAt(0);
}

QString ZaloOfflineStore::messageText(const QString& msgId) const {
    if (!m_db.isOpen() || msgId.isEmpty()) return {};
    Db::Query& q = Db::cached(m_messageTextQuery, m_db, QStringLiteral("SELECT text FROM messages WHERE id = :id;"));
    q.bindValue(QStringLiteral(":id"), msgId);
    if (!q.exec() || !q.next()) return {};
    return q.textAt(0);
}

QSet<QString> ZaloOfflineStore::reactedMessageIds(const QStringList& ids) const {
    return m_db.isOpen() ? reactedMessageIds(m_db, ids) : QSet<QString>();
}

QSet<QString> ZaloOfflineStore::reactedMessageIds(const Db::Database& db, const QStringList& ids) {
    constexpr int kChunk = 500;
    QSet<QString> out;
    for (qsizetype i = 0; i < ids.size(); i += kChunk) {
        const QStringList chunk = ids.mid(i, kChunk);
        QStringList marks;
        marks.reserve(chunk.size());
        for (qsizetype j = 0; j < chunk.size(); ++j) marks << QStringLiteral("?");
        Db::Query q(db);
        q.prepare(QStringLiteral("SELECT DISTINCT msg_id FROM reaction_events WHERE msg_id IN (%1);").arg(marks.join(',')));
        for (const QString& id : chunk) q.addBindValue(id);
        if (q.exec()) {
            while (q.next()) out.insert(q.textAt(0));
        }
    }
    return out;
}

QHash<QString, QString> ZaloOfflineStore::savedMessageSenders(const QStringList& ids) const {
    constexpr int kChunk = 500;
    QHash<QString, QString> out;
    if (!m_db.isOpen()) return out;
    for (int i = 0; i < ids.size(); i += kChunk) {
        const QStringList chunk = ids.mid(i, kChunk);
        QStringList marks;
        marks.reserve(chunk.size());
        for (int j = 0; j < chunk.size(); ++j) marks << QStringLiteral("?");
        Db::Query q(m_db);
        q.prepare(QStringLiteral("SELECT id, sender_id FROM messages WHERE id IN (%1);").arg(marks.join(',')));
        for (const QString& id : chunk) q.addBindValue(id);
        if (q.exec()) {
            while (q.next()) out.insert(q.textAt(0), q.textAt(1));
        }
    }
    return out;
}

ZaloOfflineStore::ServerCopyMap ZaloOfflineStore::serverCopiesFor(const QString& convId, const QStringList& cliIds) {
    ServerCopyMap out;
    if (!m_db.isOpen() || convId.isEmpty() || cliIds.isEmpty()) return out;
    constexpr int kChunk = 500;
    for (int start = 0; start < cliIds.size(); start += kChunk) {
        const QStringList chunk = cliIds.mid(start, kChunk);
        QStringList marks;
        marks.reserve(chunk.size());
        for (int i = 0; i < chunk.size(); ++i) marks.append(QStringLiteral("?"));
        Db::Query q(m_db);
        q.prepare(QStringLiteral("SELECT cli_msg_id, id, is_mine, sender_id FROM messages WHERE conv_id = ? AND cli_msg_id IN (%1) "
                                 "AND cli_msg_id <> '' AND instr(id, '_') = 0;")
                      .arg(marks.join(QLatin1Char(','))));
        q.addBindValue(convId);
        for (const QString& cli : chunk) q.addBindValue(cli);
        if (!q.exec()) continue;
        while (q.next()) {
            out[q.textAt(0)].append(ServerCopyCandidate{q.textAt(1), static_cast<int>(q.int64At(2)) == 1,
                                                                  q.textAt(3)});
        }
    }
    return out;
}

int ZaloOfflineStore::correctMessageSenders(const QHash<QString, QString>& senders) {
    if (!m_db.isOpen() || senders.isEmpty()) return 0;
    int changed = 0;
    beginBatch();
    Db::Query q(m_db);
    q.prepare(QStringLiteral("UPDATE messages SET sender_id = :sender WHERE id = :id AND is_mine = 0 AND (sender_id IS NULL OR sender_id <> :sender);"));
    Db::Query read(m_db);
    read.prepare(QStringLiteral("SELECT raw FROM messages WHERE id = :id;"));
    Db::Query write(m_db);
    write.prepare(QStringLiteral("UPDATE messages SET raw = :raw WHERE id = :id;"));
    for (auto it = senders.cbegin(); it != senders.cend(); ++it) {
        if (it.value().isEmpty()) continue;
        q.bindValue(QStringLiteral(":sender"), it.value());
        q.bindValue(QStringLiteral(":id"), it.key());
        if (!q.exec() || q.numRowsAffected() <= 0) continue;
        ++changed;
        read.bindValue(QStringLiteral(":id"), it.key());
        if (!read.exec() || !read.next()) continue;
        QJsonObject raw = decodeRaw(read.value(0));
        read.finish();
        if (!raw.contains(QLatin1String("uidFrom"))) continue;
        raw.insert(QStringLiteral("uidFrom"), it.value());
        write.bindValue(QStringLiteral(":raw"), encodeRaw(raw));
        write.bindValue(QStringLiteral(":id"), it.key());
        write.exec();
    }
    endBatch();
    return changed;
}

bool ZaloOfflineStore::setMessageReaction(const QString& msgId, const QString& summary) {
    if (!m_db.isOpen() || msgId.isEmpty()) return false;
    Db::Query& q = Db::cached(m_setMessageReactionQuery, m_db, QStringLiteral("UPDATE messages SET reaction = :r WHERE id = :id;"));
    q.bindValue(QStringLiteral(":r"), summary);
    q.bindValue(QStringLiteral(":id"), msgId);
    return q.exec();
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
    Db::Query q(m_db);
    for (const char* table : {"messages", "reactions", "reaction_events", "unread_reactions", "conversations", "profiles",
                              "read_points", "sync_checkpoints", "message_tombstones"}) {
        q.exec(QStringLiteral("DELETE FROM %1;").arg(QLatin1String(table)));
    }
    q.exec(QStringLiteral("DELETE FROM meta WHERE key NOT IN "
           "('fts_version', 'ttl_version', 'media_label_cleanup', 'dedup_cli_version', 'raw_codec', "
           "'recall_scrub_version', 'ts_index_version');"));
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

bool ZaloOfflineStore::saveMessage(const QString& convId, const Models::MessageItem& item, const QJsonObject& raw,
                                   bool isGroup) {
    if (!m_db.isOpen() || item.id.isEmpty() || item.id.startsWith(QLatin1String("local-"))) return false;
    const Tombstone tomb = tombstoneFor(convId, item.id, item.senderId);
    if (tomb.kind == QLatin1String("remove")) return false;
    if (!tomb.kind.isEmpty() && !item.isRecalled) {
        Models::MessageItem placeholder = item;
        placeholder.isRecalled = true;
        placeholder.text = tomb.text;
        placeholder.messageType = QStringLiteral("text");
        placeholder.mediaUrl.clear();
        placeholder.href.clear();
        return saveMessage(convId, placeholder, raw, isGroup);
    }
    BatchScope batch(this);

    if (!item.cliMsgId.isEmpty() && item.cliMsgId != QLatin1String("0")) {
        Db::cached(m_checkCliMsgQuery, m_db, QString::fromLatin1(kSqlFindCliDuplicates));
        m_checkCliMsgQuery->bindValue(QStringLiteral(":conv"), convId);
        m_checkCliMsgQuery->bindValue(QStringLiteral(":cli"), item.cliMsgId);
        m_checkCliMsgQuery->bindValue(QStringLiteral(":id"), item.id);
        QStringList stale;
        if (m_checkCliMsgQuery->exec()) {
            while (m_checkCliMsgQuery->next()) {
                const QString existingId = m_checkCliMsgQuery->textAt(0);
                if (existingId.startsWith(QLatin1String("local-")) || m_checkCliMsgQuery->textAt(1) == item.senderId) stale << existingId;
            }
        }
        m_checkCliMsgQuery->finish();
        for (const QString& oldId : stale) {
            Db::cached(m_deleteMessageByIdQuery, m_db, QStringLiteral("DELETE FROM messages WHERE id = :oldId;"));
            m_deleteMessageByIdQuery->bindValue(QStringLiteral(":oldId"), oldId);
            if (m_deleteMessageByIdQuery->exec() && m_deleteMessageByIdQuery->numRowsAffected() > 0) ++m_saveStats.deduped;
        }
    }

    Db::cached(m_messageExistsQuery, m_db, QStringLiteral("SELECT media_url, href, file_size, is_recalled, sender_id, seen_uids FROM messages WHERE id = ?1;"));
    bindNullableText(*m_messageExistsQuery, 1, item.id);
    const bool found = m_messageExistsQuery->exec() && m_messageExistsQuery->next();
    Models::MessageItem stored;
    bool storedRecalled = false;
    QString storedSender;
    QString storedSeenUids;
    if (found) {
        stored.mediaUrl = m_messageExistsQuery->textAt(0);
        stored.href = m_messageExistsQuery->textAt(1);
        stored.fileSize = m_messageExistsQuery->int64At(2);
        storedRecalled = m_messageExistsQuery->int64At(3) != 0;
        storedSender = m_messageExistsQuery->textAt(4);
        storedSeenUids = m_messageExistsQuery->textAt(5);
    }
    m_messageExistsQuery->finish();
    const bool replacePlaceholder = storedRecalled && !item.isRecalled && !storedSender.isEmpty()
                                    && !item.senderId.isEmpty() && storedSender != item.senderId;
    if (replacePlaceholder) {
        Db::cached(m_deleteMessageByIdQuery, m_db, QStringLiteral("DELETE FROM messages WHERE id = :oldId;"));
        m_deleteMessageByIdQuery->bindValue(QStringLiteral(":oldId"), item.id);
        m_deleteMessageByIdQuery->exec();
    }
    const bool existed = found && !replacePlaceholder;
    const bool recalled = item.isRecalled || (existed && storedRecalled);
    std::optional<Models::MessageItem> kept;
    static const QSet<QString> attachmentTypes{QStringLiteral("image"), QStringLiteral("video"),
                                               QStringLiteral("file"), QStringLiteral("voice")};
    if (existed && m_archived && !recalled && attachmentTypes.contains(item.messageType)) {
        if (stored.mediaUrl != item.mediaUrl || stored.href != item.href) {
            Models::MessageItem rebuilt = item;
            keepArchivedAttachment(stored, &rebuilt, m_archived);
            if (rebuilt.mediaUrl != item.mediaUrl || rebuilt.href != item.href) kept = std::move(rebuilt);
        }
    }
    const Models::MessageItem& out = kept ? *kept : item;

    Db::cached(m_saveMessageQuery, m_db, QStringLiteral(
        "INSERT INTO messages (id, conv_id, sender_name, text, time_str, is_mine, is_e2ee, reaction, message_type, "
        "media_url, ts, sender_id, sender_avatar, status, is_recalled, cli_msg_id, quote_msg_id, quote_sender, "
        "quote_text, is_group, raw, href, file_size, expire_on, seen_uids) VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, "
        "?10, ?11, ?12, ?13, ?14, ?15, ?16, ?17, ?18, ?19, ?20, ?21, ?22, ?23, ?24, ?25) "
        "ON CONFLICT(id) DO UPDATE SET conv_id = excluded.conv_id, sender_name = excluded.sender_name, "
        "text = CASE WHEN messages.is_recalled = 1 THEN messages.text ELSE excluded.text END, "
        "time_str = excluded.time_str, is_mine = excluded.is_mine, "
        "is_e2ee = excluded.is_e2ee, reaction = CASE WHEN coalesce(excluded.reaction, '') <> '' "
        "THEN excluded.reaction ELSE messages.reaction END, "
        "message_type = CASE WHEN messages.is_recalled = 1 THEN messages.message_type ELSE excluded.message_type END, "
        "media_url = CASE WHEN messages.is_recalled = 1 THEN '' ELSE excluded.media_url END, ts = excluded.ts, sender_id = excluded.sender_id, "
        "sender_avatar = excluded.sender_avatar, "
        "status = CASE "
        "WHEN messages.status = 'seen' THEN 'seen' "
        "WHEN excluded.status = 'seen' THEN 'seen' "
        "WHEN messages.status = 'delivered' THEN 'delivered' "
        "WHEN excluded.status = 'delivered' THEN 'delivered' "
        "WHEN messages.status = 'sent' THEN 'sent' "
        "ELSE excluded.status END, "
        "is_recalled = MAX(messages.is_recalled, excluded.is_recalled), "
        "cli_msg_id = excluded.cli_msg_id, quote_msg_id = excluded.quote_msg_id, "
        "quote_sender = excluded.quote_sender, quote_text = excluded.quote_text, is_group = excluded.is_group, "
        "href = excluded.href, file_size = excluded.file_size, "
        "expire_on = CASE WHEN length(coalesce(excluded.raw, '')) > 0 THEN excluded.expire_on "
        "ELSE messages.expire_on END, "
        "raw = COALESCE(NULLIF(excluded.raw, ''), messages.raw), "
        "seen_uids = CASE WHEN length(coalesce(excluded.seen_uids, '')) > 0 "
        "THEN excluded.seen_uids ELSE messages.seen_uids END;"));
    Db::Query& q = *m_saveMessageQuery;
    bindNullableText(q, 1, item.id);
    bindNullableText(q, 2, convId);
    bindNullableText(q, 3, item.senderName);
    bindNullableText(q, 4, item.text);
    bindNullableText(q, 5, item.timeStr);
    q.bindInt64(6, item.isMine ? 1 : 0);
    q.bindInt64(7, item.isE2EE ? 1 : 0);
    bindNullableText(q, 8, item.reaction);
    bindNullableText(q, 9, item.messageType);
    bindNullableText(q, 10, out.mediaUrl);
    q.bindInt64(11, item.ts);
    bindNullableText(q, 12, item.senderId);
    bindNullableText(q, 13, item.senderAvatar);
    bindNullableText(q, 14, item.status);
    q.bindInt64(15, item.isRecalled ? 1 : 0);
    bindNullableText(q, 16, item.cliMsgId);
    bindNullableText(q, 17, item.quoteMsgId);
    bindNullableText(q, 18, item.quoteSender);
    bindNullableText(q, 19, item.quoteText);
    q.bindInt64(20, isGroup ? 1 : 0);
    const QByteArray encoded = kept ? QByteArray() : encodeRaw(recalled ? recalledRaw(raw) : raw);
    bindNullableBlob(q, 21, encoded);
    bindNullableText(q, 22, out.href);
    q.bindInt64(23, out.fileSize);
    q.bindInt64(24, expiryOf(raw, item.ts));
    QStringList seenUidsToSave;
    if (existed && !item.seenUids.isEmpty()) {
        seenUidsToSave = mergeSeenUids(storedSeenUids.split(QLatin1Char(','), Qt::SkipEmptyParts), item.seenUids);
    } else if (!item.seenUids.isEmpty()) {
        seenUidsToSave = mergeSeenUids({}, item.seenUids);
    }
    bindNullableText(q, 25, seenUidsToSave.join(QLatin1Char(',')));
    if (!q.exec()) {
        qWarning().noquote() << "offline store: message save failed:" << q.lastErrorText();
        ++m_saveStats.failed;
        return false;
    }
    if (existed) ++m_saveStats.updated;
    else ++m_saveStats.inserted;
    const qint64 rowid = existed ? -1 : q.lastInsertId().toLongLong();
    if (recalled) scrubRecalled(item.id);
    indexMessage(item.id, item, rowid);
    return true;
}

bool ZaloOfflineStore::recordGroupSeen(const QString& msgId, const QString& userId) {
    if (!m_db.isOpen() || msgId.isEmpty() || userId.isEmpty()) return false;
    Db::Query& r = Db::cached(m_groupSeenSelectQuery, m_db, QStringLiteral("SELECT seen_uids FROM messages WHERE id = :id LIMIT 1;"));
    Db::cached(m_groupSeenUpdateQuery, m_db, QStringLiteral("UPDATE messages SET status = 'seen', seen_uids = :seen WHERE id = :id;"));
    r.bindValue(QStringLiteral(":id"), msgId);
    QStringList seen;
    if (r.exec() && r.next()) seen = r.textAt(0).split(QLatin1Char(','), Qt::SkipEmptyParts);
    r.finish();
    if (seen.contains(userId)) return true;
    seen.append(userId);
    Db::Query& q = *m_groupSeenUpdateQuery;
    q.bindValue(QStringLiteral(":seen"), seen.join(QLatin1Char(',')));
    q.bindValue(QStringLiteral(":id"), msgId);
    return q.exec() && q.numRowsAffected() > 0;
}

bool ZaloOfflineStore::markDirectSeenUpTo(const QString& convId, const QString& msgId) {
    if (!m_db.isOpen() || convId.isEmpty() || msgId.isEmpty()) return false;
    Db::Query q(m_db);
    q.prepare(QStringLiteral(
        "UPDATE messages SET status = 'seen' "
        "WHERE conv_id = :conv AND is_mine = 1 "
        "AND ts <= (SELECT ts FROM messages WHERE id = :id AND conv_id = :conv) "
        "AND status IN ('', 'sent', 'delivered');"));
    q.bindValue(QStringLiteral(":conv"), convId);
    q.bindValue(QStringLiteral(":id"), msgId);
    return q.exec();
}

QJsonObject ZaloOfflineStore::rawMessage(const QString& msgId) const {
    if (!m_db.isOpen() || msgId.isEmpty()) return {};
    Db::Query q(m_db);
    q.prepare(QStringLiteral("SELECT raw FROM messages WHERE id = :id LIMIT 1;"));
    q.bindValue(QStringLiteral(":id"), msgId);
    if (!q.exec() || !q.next()) return {};
    return decodeRaw(q.value(0));
}

bool ZaloOfflineStore::isAnimatedImageHref(const QString& msgType, const QString& href) {
    if (href.isEmpty()) return false;
    if (msgType == QLatin1String("chat.gif")) return true;
    const QUrl hrefUrl(href);
    const QString hrefPath = hrefUrl.path().toLower();
    const QString hrefHost = hrefUrl.host().toLower();
    return hrefPath.endsWith(QLatin1String(".gif")) || hrefPath.endsWith(QLatin1String("_gif"))
           || hrefHost.contains(QLatin1String("zgif")) || hrefHost.contains(QLatin1String("zalo-gif"));
}

namespace {

QString messageColumns(const QString& rawExpr) {
    return QStringLiteral("id, sender_name, text, time_str, is_mine, is_e2ee, reaction, message_type, media_url, ts, sender_id, "
                          "sender_avatar, status, is_recalled, cli_msg_id, quote_msg_id, quote_sender, quote_text, ")
           + rawExpr + QStringLiteral(", href, file_size, rowid AS r, seen_uids");
}

struct MessageRowReader {
    QSet<QString> stringPool;

    QString internShared(QString s) {
        if (s.isEmpty()) return s;
        auto it = stringPool.constFind(s);
        if (it != stringPool.cend()) return *it;
        if (stringPool.size() < 512) stringPool.insert(s);
        return s;
    }

    Models::MessageItem read(const Db::Query& q, QHash<QString, QJsonObject>* raws) {
        Models::MessageItem item;
        item.id = q.textAt(0);
        item.senderName = internShared(q.textAt(1));
        item.text = q.textAt(2);
        item.timeStr = q.textAt(3);
        item.isMine = static_cast<int>(q.int64At(4)) == 1;
        item.isE2EE = static_cast<int>(q.int64At(5)) == 1;
        item.reaction = q.textAt(6);
        item.messageType = Models::MessageModel::internMessageType(q.textAt(7));
        item.mediaUrl = q.textAt(8);
        item.ts = q.int64At(9);
        if (item.ts < 946684800000LL) item.timeStr.clear();
        item.senderId = internShared(q.textAt(10));
        item.senderAvatar = internShared(q.textAt(11));
        item.status = Models::MessageModel::internStatus(q.textAt(12));
        item.isRecalled = static_cast<int>(q.int64At(13)) == 1;
        item.cliMsgId = q.textAt(14);
        item.quoteMsgId = q.textAt(15);
        item.quoteSender = internShared(q.textAt(16));
        item.quoteText = q.textAt(17);
        item.href = q.textAt(19);
        item.fileSize = q.int64At(20);
        const QString seenColumn = q.textAt(22);
        if (!seenColumn.isEmpty()) item.seenUids = seenColumn.split(QLatin1Char(','), Qt::SkipEmptyParts);
        const bool needRaw = raws != nullptr
            || (item.messageType == QLatin1String("image") && !item.href.isEmpty()
                && !ZaloOfflineStore::isAnimatedImageHref(QString(), item.href));
        const QJsonObject raw = needRaw ? ZaloOfflineStore::decodeRaw(q.value(18)) : QJsonObject();
        if (item.messageType == QLatin1String("image")
            && ZaloOfflineStore::isAnimatedImageHref(raw.value(QLatin1String("msgType")).toString(), item.href)) {
            item.extra.insert(QStringLiteral("animatedUrl"), item.href);
        }
        if (!item.isMine) Network::UrlPolicy::sanitizeRemoteReferences(&item.mediaUrl, &item.href, &item.extra);
        if (raws && !raw.isEmpty()) raws->insert(item.id, raw);
        return item;
    }
};

}

static QVector<Models::MessageItem> loadMessagesOn(const Db::Database& db, const QString& convId, QHash<QString, QJsonObject>* raws, int limit, qint64 beforeTs) {
    QVector<Models::MessageItem> list;
    if (!db.isOpen()) return list;

    Db::Query q(db);
    const QString rawCol = raws ? QStringLiteral("raw")
                                : QStringLiteral("CASE WHEN message_type = 'image' AND href <> '' THEN raw ELSE NULL END");
    const QString columns = messageColumns(rawCol);
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    if (beforeTs <= 0) {
        q.prepare(QStringLiteral("SELECT * FROM (SELECT %1 FROM messages WHERE conv_id = ?1 "
                                 "AND (expire_on = 0 OR expire_on > ?2) ORDER BY ts DESC, r DESC LIMIT ?3) "
                                 "ORDER BY ts ASC, r ASC;").arg(columns));
        bindNullableText(q, 1, convId);
        q.bindInt64(2, now);
        q.bindInt64(3, limit);
    } else {
        q.prepare(QStringLiteral("SELECT * FROM (SELECT %1 FROM messages WHERE conv_id = ?1 "
                                 "AND ts <= ?2 AND (expire_on = 0 OR expire_on > ?3) ORDER BY ts DESC, r DESC LIMIT ?4) "
                                 "ORDER BY ts ASC, r ASC;").arg(columns));
        bindNullableText(q, 1, convId);
        q.bindInt64(2, beforeTs);
        q.bindInt64(3, now);
        q.bindInt64(4, limit);
    }
    if (q.exec()) {
        MessageRowReader reader;
        while (q.next()) list.append(reader.read(q, raws));
    }
    return list;
}

QVector<Models::MessageItem> ZaloOfflineStore::loadMessages(const QString& convId, QHash<QString, QJsonObject>* raws,
                                                            int limit, qint64 beforeTs) {
    return loadMessagesOn(m_db, convId, raws, limit, beforeTs);
}

QHash<QString, Models::MessageItem> ZaloOfflineStore::loadLatestMessages(const QStringList& convIds) {
    QHash<QString, Models::MessageItem> out;
    if (!m_db.isOpen() || convIds.isEmpty()) return out;
    Db::Query q(m_db);
    const QString columns = messageColumns(QStringLiteral("CASE WHEN message_type = 'image' AND href <> '' THEN raw ELSE NULL END"));
    if (!q.prepare(QStringLiteral("SELECT %1 FROM messages WHERE conv_id = :conv_id "
                                  "AND (expire_on = 0 OR expire_on > :now) ORDER BY ts DESC, r DESC LIMIT 1;").arg(columns))) {
        return out;
    }
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    MessageRowReader reader;
    out.reserve(convIds.size());
    for (const QString& convId : convIds) {
        q.bindValue(QStringLiteral(":conv_id"), convId);
        q.bindValue(QStringLiteral(":now"), now);
        if (q.exec() && q.next()) out.insert(convId, reader.read(q, nullptr));
        q.finish();
    }
    return out;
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

bool ZaloOfflineStore::reparseStoredChunk(const StoredReparseFn& fn, qint64& afterRowId, int limit, QSet<QString>& touched,
                                          const ArchivedFn& archived) {
    if (!m_db.isOpen() || limit <= 0) return false;
    if (m_batchDepth > 0) return true;
    const qint64 startRowId = afterRowId;
    struct Update { QString id; QString convId; Models::MessageItem item; };
    QVector<Update> updates;
    int scanned = 0;
    {
        Db::Query r(m_db);
        r.prepare(QStringLiteral("SELECT rowid, id, conv_id, is_group, raw, text, message_type, media_url, href FROM messages "
                  "WHERE rowid > :after AND is_recalled = 0 AND raw IS NOT NULL AND length(raw) > 0 "
                  "ORDER BY rowid LIMIT :limit;"));
        r.bindValue(QStringLiteral(":after"), afterRowId);
        r.bindValue(QStringLiteral(":limit"), limit);
        r.exec();
        while (r.next()) {
            ++scanned;
            afterRowId = r.int64At(0);
            const QJsonObject raw = decodeRaw(r.value(4));
            if (raw.isEmpty()) continue;
            Models::MessageItem item;
            if (!fn(raw, static_cast<int>(r.int64At(3)) == 1, &item)) continue;
            Models::MessageItem stored;
            stored.mediaUrl = r.textAt(7);
            stored.href = r.textAt(8);
            keepArchivedAttachment(stored, &item, archived);
            if (item.text == r.textAt(5) && item.messageType == r.textAt(6) &&
                item.mediaUrl == r.textAt(7) && item.href == r.textAt(8)) {
                continue;
            }
            updates.append({r.textAt(1), r.textAt(2), item});
        }
    }
    const bool more = scanned == limit;
    if (updates.isEmpty()) return more;
    if (!beginWriteTransaction()) {
        afterRowId = startRowId;
        return true;
    }
    QSet<QString> chunkTouched;
    Db::Query w(m_db);
    w.prepare(QStringLiteral("UPDATE messages SET text = :text, message_type = :type, href = :href, media_url = :media WHERE id = :id;"));
    for (const Update& u : std::as_const(updates)) {
        w.bindValue(QStringLiteral(":text"), u.item.text);
        w.bindValue(QStringLiteral(":type"), u.item.messageType);
        w.bindValue(QStringLiteral(":href"), u.item.href);
        w.bindValue(QStringLiteral(":media"), u.item.mediaUrl);
        w.bindValue(QStringLiteral(":id"), u.id);
        if (!w.exec()) continue;
        indexMessage(u.id, u.item);
        chunkTouched.insert(u.convId);
    }
    if (!m_db.commit()) {
        m_db.rollback();
        afterRowId = startRowId;
        return true;
    }
    touched.unite(chunkTouched);
    return more;
}

qint64 ZaloOfflineStore::expiryOf(const QJsonObject& raw, qint64 ts) {
    static const QSet<QString> broadcast{QStringLiteral("chat.webcontent"), QStringLiteral("chat.webcontent.v2"),
                                         QStringLiteral("chat.list.action"), QStringLiteral("chat.ecard")};
    if (ts <= 0 || broadcast.contains(raw.value("msgType").toString())) return 0;
    const qint64 ttl = raw.value("ttl").toVariant().toLongLong();
    return ttl > 0 ? ts + ttl : 0;
}

QVector<QPair<QString, QString>> ZaloOfflineStore::purgeExpired(qint64 now) {
    BatchScope batch(this);
    QVector<QPair<QString, QString>> gone;
    if (!m_db.isOpen()) return gone;
    Db::Query q(m_db);
    q.prepare(QStringLiteral("SELECT conv_id, id FROM messages WHERE expire_on > 0 AND expire_on <= :now;"));
    q.bindValue(QStringLiteral(":now"), now);
    if (q.exec()) {
        while (q.next()) gone.append({q.textAt(0), q.textAt(1)});
    }
    if (gone.isEmpty()) return gone;
    q.prepare(QStringLiteral("DELETE FROM reaction_events WHERE msg_id IN (SELECT id FROM messages WHERE expire_on > 0 AND expire_on <= :now);"));
    q.bindValue(QStringLiteral(":now"), now);
    q.exec();
    q.prepare(QStringLiteral("DELETE FROM unread_reactions WHERE msg_id IN (SELECT id FROM messages WHERE expire_on > 0 AND expire_on <= :now);"));
    q.bindValue(QStringLiteral(":now"), now);
    q.exec();
    q.prepare(QStringLiteral("DELETE FROM messages WHERE expire_on > 0 AND expire_on <= :now;"));
    q.bindValue(QStringLiteral(":now"), now);
    q.exec();
    return gone;
}

qint64 ZaloOfflineStore::nextExpiry(qint64 now) const {
    if (!m_db.isOpen()) return 0;
    Db::Query q(m_db);
    q.prepare(QString::fromLatin1(kSqlNextExpiry));
    q.bindValue(QStringLiteral(":now"), now);
    return (q.exec() && q.next()) ? q.int64At(0) : 0;
}

bool ZaloOfflineStore::markRecalled(const QString& convId, const QString& msgId, const QString& placeholder) {
    if (!m_db.isOpen() || convId.isEmpty() || msgId.isEmpty()) return false;
    Db::Query q(m_db);
    q.prepare(QStringLiteral("UPDATE messages SET is_recalled = 1, text = :text, message_type = 'text', media_url = '', "
              "reaction = '' WHERE id = :id AND conv_id = :conv;"));
    q.bindValue(QStringLiteral(":text"), placeholder);
    q.bindValue(QStringLiteral(":id"), msgId);
    q.bindValue(QStringLiteral(":conv"), convId);
    if (!q.exec()) return false;
    const bool touched = q.numRowsAffected() > 0;
    if (touched) scrubRecalled(msgId);
    removeUnreadReactions(msgId);
    Models::MessageItem gone;
    gone.isRecalled = true;
    if (touched) indexMessage(msgId, gone);
    return touched;
}

ZaloOfflineStore::Tombstone ZaloOfflineStore::tombstoneFor(const QString& convId, const QString& msgId,
                                                          const QString& senderId) const {
    Tombstone out;
    if (!m_db.isOpen() || convId.isEmpty() || msgId.isEmpty()) return out;
    Db::cached(m_tombstoneQuery, m_db, QStringLiteral("SELECT kind, actor, text FROM message_tombstones WHERE conv_id = ?1 AND msg_id = ?2;"));
    bindNullableText(*m_tombstoneQuery, 1, convId);
    bindNullableText(*m_tombstoneQuery, 2, msgId);
    if (!m_tombstoneQuery->exec() || !m_tombstoneQuery->next()) {
        m_tombstoneQuery->finish();
        return out;
    }
    if (m_tombstoneQuery->textAt(1) == senderId) {
        out.kind = m_tombstoneQuery->textAt(0);
        out.actor = m_tombstoneQuery->textAt(1);
        out.text = m_tombstoneQuery->textAt(2);
    }
    m_tombstoneQuery->finish();
    return out;
}

QHash<QString, ZaloOfflineStore::Tombstone> ZaloOfflineStore::tombstonesForConversation(const QString& convId) const {
    QHash<QString, Tombstone> out;
    if (!m_db.isOpen() || convId.isEmpty()) return out;
    Db::Query q(m_db);
    q.prepare(QStringLiteral("SELECT msg_id, kind, actor, text FROM message_tombstones WHERE conv_id = :c;"));
    q.bindValue(QStringLiteral(":c"), convId);
    if (!q.exec()) return out;
    while (q.next()) {
        Tombstone t;
        t.kind = q.textAt(1);
        t.actor = q.textAt(2);
        t.text = q.textAt(3);
        out.insert(q.textAt(0), t);
    }
    return out;
}

void ZaloOfflineStore::upsertTombstone(const QString& convId, const QString& msgId, const QString& kind,
                                       const QString& actor, const QString& text, qint64 ts) {
    Db::Query q(m_db);
    q.prepare(QStringLiteral("INSERT INTO message_tombstones (conv_id, msg_id, kind, actor, text, ts) "
              "VALUES (:c, :m, :k, :a, :t, :ts) ON CONFLICT(conv_id, msg_id) DO UPDATE SET "
              "kind = excluded.kind, actor = excluded.actor, text = excluded.text, ts = excluded.ts;"));
    q.bindValue(QStringLiteral(":c"), convId);
    q.bindValue(QStringLiteral(":m"), msgId);
    q.bindValue(QStringLiteral(":k"), kind);
    q.bindValue(QStringLiteral(":a"), actor);
    q.bindValue(QStringLiteral(":t"), text.isNull() ? QStringLiteral("") : text);
    q.bindValue(QStringLiteral(":ts"), ts > 0 ? ts : QDateTime::currentMSecsSinceEpoch());
    q.exec();
    pruneTombstones(m_db);
}

bool ZaloOfflineStore::recordRecall(const QString& convId, const QString& msgId, const QString& kind,
                                    const QString& actor, const QString& placeholder, qint64 ts) {
    if (!m_db.isOpen() || convId.isEmpty() || msgId.isEmpty() || actor.isEmpty()) return false;
    if (kind != QLatin1String("undo") && kind != QLatin1String("delete")) return false;
    BatchScope batch(this);
    upsertTombstone(convId, msgId, kind, actor, placeholder, ts);
    Db::Query exists(m_db);
    exists.prepare(QStringLiteral("SELECT 1 FROM messages WHERE id = :id AND conv_id = :c;"));
    exists.bindValue(QStringLiteral(":id"), msgId);
    exists.bindValue(QStringLiteral(":c"), convId);
    if (exists.exec() && exists.next()) {
        exists.finish();
        return markRecalled(convId, msgId, placeholder);
    }
    exists.finish();
    Db::Query q(m_db);
    q.prepare(QStringLiteral("INSERT INTO messages (id, conv_id, text, message_type, is_recalled, sender_id, is_mine, ts) "
              "VALUES (:id, :c, :text, 'text', 1, :actor, :mine, :ts);"));
    q.bindValue(QStringLiteral(":id"), msgId);
    q.bindValue(QStringLiteral(":c"), convId);
    q.bindValue(QStringLiteral(":text"), placeholder);
    q.bindValue(QStringLiteral(":actor"), actor);
    q.bindValue(QStringLiteral(":mine"), actor == ownerUid() ? 1 : 0);
    q.bindValue(QStringLiteral(":ts"), ts);
    if (!q.exec()) return false;
    Models::MessageItem gone;
    gone.isRecalled = true;
    indexMessage(msgId, gone);
    return true;
}

bool ZaloOfflineStore::deleteMessage(const QString& msgId) {
    BatchScope batch(this);
    if (!m_db.isOpen() || msgId.isEmpty()) return false;
    Db::Query found(m_db);
    found.prepare(QStringLiteral("SELECT conv_id, sender_id FROM messages WHERE id = :id;"));
    found.bindValue(QStringLiteral(":id"), msgId);
    const bool exists = found.exec() && found.next();
    const QString convId = exists ? found.textAt(0) : QString();
    const QString sender = exists ? found.textAt(1) : QString();
    found.finish();
    Db::Query q(m_db);
    q.prepare(QStringLiteral("DELETE FROM reaction_events WHERE msg_id = :id;"));
    q.bindValue(QStringLiteral(":id"), msgId);
    q.exec();
    removeUnreadReactions(msgId);
    q.prepare(QStringLiteral("DELETE FROM messages WHERE id = :id;"));
    q.bindValue(QStringLiteral(":id"), msgId);
    const bool removed = q.exec();
    if (removed && !convId.isEmpty() && !sender.isEmpty()) upsertTombstone(convId, msgId, "remove", sender, QString(), 0);
    return removed;
}

static int countIncomingAfterOn(const Db::Database& db, const QString& convId, qulonglong readPoint) {
    if (!db.isOpen() || convId.isEmpty()) return -1;
    Db::Query exists(db);
    exists.prepare(QStringLiteral("SELECT 1 FROM messages WHERE conv_id = :conv LIMIT 1;"));
    exists.bindValue(QStringLiteral(":conv"), convId);
    if (!exists.exec() || !exists.next()) return -1;
    Db::Query q(db);
    q.prepare(QStringLiteral("SELECT COALESCE(SUM(CASE WHEN is_mine = 0 AND is_recalled = 0 AND id NOT GLOB '*[^0-9]*' "
              "AND length(id) > 0 AND CAST(id AS INTEGER) > :point THEN 1 ELSE 0 END), 0) "
              "FROM messages WHERE conv_id = :conv "
              "AND ts >= COALESCE((SELECT ts FROM messages WHERE conv_id = :conv2 AND id = :pid), 0);"));
    q.bindValue(QStringLiteral(":conv"), convId);
    q.bindValue(QStringLiteral(":conv2"), convId);
    q.bindValue(QStringLiteral(":point"), static_cast<qint64>(readPoint));
    q.bindValue(QStringLiteral(":pid"), QString::number(readPoint));
    if (!q.exec() || !q.next()) return -1;
    return static_cast<int>(q.int64At(0));
}

int ZaloOfflineStore::countIncomingAfter(const QString& convId, qulonglong readPoint) const {
    return countIncomingAfterOn(m_db, convId, readPoint);
}

QSet<QString> ZaloOfflineStore::conversationsWithUnreadMatching(const RawMatcher& matches) const {
    QSet<QString> out;
    if (!m_db.isOpen() || !matches) return out;
    Db::Query q(m_db);
    if (!q.exec(QStringLiteral("SELECT m.conv_id, m.raw FROM conversations c "
                               "JOIN read_points r ON r.conv_id = c.id "
                               "JOIN messages m ON m.conv_id = c.id "
                               "WHERE c.unread_count > 0 "
                               "AND m.is_mine = 0 AND m.is_recalled = 0 AND m.raw IS NOT NULL "
                               "AND m.id <> '' AND m.id NOT GLOB '*[^0-9]*' "
                               "AND CAST(r.msg_id AS INTEGER) > 0 "
                               "AND CAST(m.id AS INTEGER) > CAST(r.msg_id AS INTEGER);"))) {
        return out;
    }
    while (q.next()) {
        const QString convId = q.textAt(0);
        if (out.contains(convId)) continue;
        if (matches(decodeRaw(q.value(1)))) out.insert(convId);
    }
    return out;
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
    const bool recovered = !active && m_syncState == "CHECKING";
    if (m_isOfflineActive != active) {
        m_isOfflineActive = active;
        emit offlineStateChanged(m_isOfflineActive);
    }
    if (m_syncState != state) {
        m_syncState = state;
        emit syncStateChanged(m_syncState);
    }
    if (recovered) emit recoveryCompleted(true);
}

void ZaloOfflineStore::startSyncRecovery() {
    m_syncState = "CHECKING";
    emit syncStateChanged(m_syncState);
}

bool ZaloOfflineStore::snapshotTo(const QString& destPath) {
    if (!m_db.isOpen() || destPath.isEmpty()) return false;
    const bool inBatch = m_batchDepth > 0;
    if (inBatch && !m_db.commit()) return false;
    QFile::remove(destPath);
    bool ok = false;
    {
        Db::Query q(m_db);
        if (m_ftsAvailable) q.exec(QStringLiteral("INSERT INTO messages_fts(messages_fts) VALUES('optimize');"));
        q.prepare(QStringLiteral("VACUUM INTO :path;"));
        q.bindValue(QStringLiteral(":path"), destPath);
        ok = q.exec();
    }
    if (inBatch && !beginWriteTransaction()) m_batchDepth = 0;
    return ok;
}

ZaloOfflineStore::ExportSummary ZaloOfflineStore::exportSummary() const {
    ExportSummary out;
    if (!m_db.isOpen()) return out;
    if (!m_dbPath.isEmpty()) out.dbBytes = QFileInfo(m_dbPath).size();
    Db::Query mc(m_db);
    if (mc.exec(QStringLiteral("SELECT COUNT(*) FROM messages;")) && mc.next()) out.messageCount = static_cast<int>(mc.int64At(0));
    Db::Query cc(m_db);
    if (cc.exec(QStringLiteral("SELECT COUNT(*) FROM conversations;")) && cc.next()) out.conversationCount = static_cast<int>(cc.int64At(0));
    return out;
}

void ZaloOfflineStore::keepArchivedAttachment(const Models::MessageItem& stored, Models::MessageItem* rebuilt,
                                              const ArchivedFn& archived) {
    if (!archived || !rebuilt) return;
    auto keep = [&](const QString& storedUrl, QString* rebuiltUrl) {
        if (storedUrl.isEmpty() || storedUrl == *rebuiltUrl) return false;
        if (!archived(storedUrl) || (!rebuiltUrl->isEmpty() && archived(*rebuiltUrl))) return false;
        *rebuiltUrl = storedUrl;
        return true;
    };
    keep(stored.href, &rebuilt->href);
    if (stored.fileSize > 0 && !stored.href.isEmpty() && rebuilt->href == stored.href && archived(stored.href))
        rebuilt->fileSize = stored.fileSize;
    keep(stored.mediaUrl, &rebuilt->mediaUrl);
}

bool ZaloOfflineStore::restoreAttachment(const AttachmentCandidate& candidate) {
    const QString mediaUrl = Network::UrlPolicy::sanitizeRemoteReference(candidate.mediaUrl);
    const QString href = Network::UrlPolicy::sanitizeRemoteReference(candidate.href);
    if (candidate.messageId.isEmpty() || (mediaUrl.isEmpty() && href.isEmpty()) || m_batchDepth > 0) return false;
    Db::Query current(m_db);
    current.prepare(QStringLiteral("SELECT raw, media_url, href FROM messages WHERE id = :id AND is_recalled = 0 "
                                   "AND message_type IN ('image', 'video', 'file', 'voice');"));
    current.bindValue(QStringLiteral(":id"), candidate.messageId);
    if (!current.exec() || !current.next()) return false;
    QHash<QString, QString> replaced;
    const QString oldMedia = current.textAt(1);
    const QString oldHref = current.textAt(2);
    if (!mediaUrl.isEmpty() && !oldMedia.isEmpty()) replaced.insert(oldMedia, mediaUrl);
    if (!href.isEmpty() && !oldHref.isEmpty()) replaced.insert(oldHref, href);
    QJsonObject raw = decodeRaw(current.value(0));
    current.finish();
    std::function<QJsonValue(const QJsonValue&)> rewrite = [&](const QJsonValue& value) -> QJsonValue {
        if (value.isString()) {
            const QString text = value.toString();
            if (replaced.contains(text)) return replaced.value(text);
            if (text.startsWith(QLatin1Char('{'))) {
                const QJsonDocument nested = QJsonDocument::fromJson(text.toUtf8());
                if (nested.isObject()) {
                    const QJsonObject rewritten = rewrite(nested.object()).toObject();
                    if (rewritten != nested.object())
                        return QString::fromUtf8(QJsonDocument(rewritten).toJson(QJsonDocument::Compact));
                }
            }
            return text;
        }
        if (value.isObject()) {
            QJsonObject object = value.toObject();
            for (auto it = object.begin(); it != object.end(); ++it) it.value() = rewrite(it.value());
            return object;
        }
        if (value.isArray()) {
            QJsonArray array = value.toArray();
            for (auto it = array.begin(); it != array.end(); ++it) *it = rewrite(*it);
            return array;
        }
        return value;
    };
    if (raw.value(QStringLiteral("content")).isObject()) {
        QJsonObject content = rewrite(raw.value(QStringLiteral("content"))).toObject();
        if (!href.isEmpty() && content.contains(QStringLiteral("href"))) content.insert(QStringLiteral("href"), href);
        if (!mediaUrl.isEmpty() && content.contains(QStringLiteral("thumb"))) content.insert(QStringLiteral("thumb"), mediaUrl);
        raw.insert(QStringLiteral("content"), content);
    }
    auto relink = [&](const QJsonValue& value) {
        QJsonObject message = rewrite(value).toObject();
        for (const char* key : {"oriUrl", "hdUrl", "normalUrl", "href"}) {
            if (!href.isEmpty() && message.contains(QLatin1String(key))) message.insert(QLatin1String(key), href);
        }
        if (!mediaUrl.isEmpty() && message.contains(QStringLiteral("thumbUrl"))) message.insert(QStringLiteral("thumbUrl"), mediaUrl);
        return message;
    };
    if (raw.value(QStringLiteral("message")).isObject())
        raw.insert(QStringLiteral("message"), relink(raw.value(QStringLiteral("message"))));
    if (raw.value(QStringLiteral("_zaloPcRecord")).isObject()) {
        QJsonObject record = rewrite(raw.value(QStringLiteral("_zaloPcRecord"))).toObject();
        if (record.value(QStringLiteral("message")).isObject())
            record.insert(QStringLiteral("message"), relink(record.value(QStringLiteral("message"))));
        raw.insert(QStringLiteral("_zaloPcRecord"), record);
    }
    Db::Query update(m_db);
    update.prepare(QStringLiteral(
        "UPDATE messages SET media_url = CASE WHEN :media <> '' THEN :media ELSE media_url END, "
        "href = CASE WHEN :href <> '' THEN :href ELSE href END, "
        "file_size = CASE WHEN :size > 0 THEN :size ELSE file_size END, raw = :raw "
        "WHERE id = :id AND is_recalled = 0 AND message_type IN ('image', 'video', 'file', 'voice');"));
    update.bindValue(QStringLiteral(":media"), mediaUrl);
    update.bindValue(QStringLiteral(":href"), href);
    update.bindValue(QStringLiteral(":size"), candidate.fileSize);
    update.bindValue(QStringLiteral(":raw"), raw.isEmpty() ? QVariant() : QVariant(encodeRaw(raw)));
    update.bindValue(QStringLiteral(":id"), candidate.messageId);
    return update.exec() && update.numRowsAffected() == 1;
}

bool ZaloOfflineStore::claimMerge(MergeResult& result) {
    if (m_batchDepth > 0) {
        result.error = QStringLiteral("Local data is still being written.");
        result.busy = true;
        return false;
    }
    resetCachedQueries();
    return true;
}

bool ZaloOfflineStore::beginMerge(MergeResult& result) {
    if (beginWriteTransaction()) return true;
    result.error = QStringLiteral("cannot begin transaction");
    return false;
}

void ZaloOfflineStore::commitMerge(MergeResult& result) {
    result.ok = m_db.commit();
    if (result.ok) return;
    result.error = m_db.lastErrorText();
    m_db.rollback();
}

ZaloOfflineStore::MergeResult ZaloOfflineStore::mergePcSnapshot(const QString& snapshotPath) {
    MergeResult result;
    Db::Database source = Db::Database::open(snapshotPath, Db::OpenMode::ReadOnly);
    if (!source.isOpen()) {
        result.error = source.lastErrorText();
        return result;
    }
    Db::Query check(source);
    if (!check.exec(QStringLiteral("PRAGMA trusted_schema=OFF;"))
        || !check.exec(QStringLiteral("PRAGMA quick_check;")) || !check.next() || check.textAt(0) != "ok") {
        result.error = QStringLiteral("Staged PC import failed its integrity check.");
        return result;
    }
    check.finish();
    if (!claimMerge(result) || !beginMerge(result)) return result;
    const auto rollback = qScopeGuard([&] { if (!result.ok) m_db.rollback(); });
    auto merge = [&](const QString& table, const QString& columns, int& added) {
        Db::Query rows(source);
        Db::Query insert(m_db);
        const auto names = columns.split(',');
        const auto placeholders = QStringList(names.size(), QStringLiteral("?")).join(',');
        if (!rows.exec(QStringLiteral("SELECT ") + columns + QStringLiteral(" FROM ") + table)
            || !insert.prepare(QStringLiteral("INSERT OR IGNORE INTO ") + table + QStringLiteral(" (") + columns
                               + QStringLiteral(") VALUES (") + placeholders + QLatin1Char(')'))) {
            result.error = rows.lastErrorText().isEmpty() ? insert.lastErrorText() : rows.lastErrorText();
            return false;
        }
        QHash<QString, QString> keptIds;
        if (table == "messages") {
            Db::Query staged(source);
            Db::Query lookup(m_db);
            if (!staged.exec(QStringLiteral("SELECT id, conv_id, cli_msg_id, sender_id FROM messages "
                                            "WHERE cli_msg_id NOT IN ('', '0')"))
                || !lookup.prepare(QStringLiteral("SELECT id FROM messages WHERE conv_id = ? AND cli_msg_id = ? "
                                                  "AND cli_msg_id <> '' AND sender_id = ? LIMIT 1"))) {
                result.error = !staged.lastErrorText().isEmpty() ? staged.lastErrorText() : lookup.lastErrorText();
                return false;
            }
            while (staged.next()) {
                bindVariantAt(lookup, 0, staged.value(1));
                bindVariantAt(lookup, 1, staged.value(2));
                bindVariantAt(lookup, 2, staged.value(3));
                if (!lookup.exec()) {
                    result.error = lookup.lastErrorText();
                    return false;
                }
                if (lookup.next() && lookup.textAt(0) != staged.textAt(0))
                    keptIds.insert(staged.textAt(0), lookup.textAt(0));
                lookup.finish();
            }
        }
        Db::Query known(m_db);
        if (table == "messages"
            && !known.prepare(QStringLiteral("SELECT id, message_type, is_recalled, media_url, href FROM messages "
                                             "WHERE conv_id = ? AND cli_msg_id = ? AND cli_msg_id <> '' AND sender_id = ? LIMIT 1"))) {
            result.error = known.lastErrorText();
            return false;
        }
        while (rows.next()) {
            Tombstone tomb;
            if (table == "messages") {
                tomb = tombstoneFor(rows.textAt(1), rows.textAt(0), rows.textAt(11));
                if (tomb.kind == QLatin1String("remove")) continue;
                const QString cli = rows.textAt(15);
                if (!cli.isEmpty() && cli != QLatin1String("0")) {
                    bindVariantAt(known, 0, rows.value(1));
                    bindVariantAt(known, 1, cli);
                    bindVariantAt(known, 2, rows.value(11));
                    if (!known.exec()) {
                        result.error = known.lastErrorText();
                        return false;
                    }
                    if (known.next()) {
                        static const QSet<QString> attachmentTypes{QStringLiteral("image"), QStringLiteral("video"),
                                                                   QStringLiteral("file"), QStringLiteral("voice")};
                        const QString type = rows.textAt(8);
                        if (known.textAt(0) != rows.textAt(0) && known.textAt(1) == type
                            && attachmentTypes.contains(type) && !(known.int64At(2) != 0) && !(rows.int64At(14) != 0)) {
                            result.attachments.append({rows.textAt(1), type, known.textAt(0),
                                                       rows.textAt(0),
                                                       known.textAt(3), known.textAt(4),
                                                       Network::UrlPolicy::sanitizeRemoteReference(rows.textAt(9)),
                                                       Network::UrlPolicy::sanitizeRemoteReference(rows.textAt(21)),
                                                       rows.int64At(22)});
                        }
                        known.finish();
                        continue;
                    }
                    known.finish();
                }
            }
            for (qsizetype column = 0; column < names.size(); ++column) bindVariantAt(insert, int(column), rows.value(int(column)));
            const bool forcedRecall = table == "messages" && !tomb.kind.isEmpty() && !(rows.int64At(14) != 0);
            if (table == "messages") {
                bindVariantAt(insert, 9, Network::UrlPolicy::sanitizeRemoteReference(rows.textAt(9)));
                bindVariantAt(insert, 21, Network::UrlPolicy::sanitizeRemoteReference(rows.textAt(21)));
                if (forcedRecall) {
                    const QByteArray scrubbed = encodeRaw(recalledRaw(decodeRaw(rows.value(20))));
                    bindVariantAt(insert, 3, tomb.text);
                    bindVariantAt(insert, 7, QString());
                    bindVariantAt(insert, 8, QStringLiteral("text"));
                    bindVariantAt(insert, 9, QString());
                    bindVariantAt(insert, 14, 1);
                    bindVariantAt(insert, 20, scrubbed.isEmpty() ? QVariant(QString()) : QVariant(scrubbed));
                    bindVariantAt(insert, 21, QString());
                    bindVariantAt(insert, 22, 0);
                }
                if (!keptIds.isEmpty() && !forcedRecall) {
                    QJsonObject raw = decodeRaw(rows.value(20));
                    QJsonObject quote = raw.value(QStringLiteral("quote")).toObject();
                    auto idText = [](const QJsonValue& value) { return Zalos::Core::Network::jsonIdText(value); };
                    QString skipped = rows.textAt(16);
                    for (const auto& field : {QStringLiteral("globalMsgId"), QStringLiteral("msgId")}) {
                        if (!skipped.isEmpty() && skipped != QLatin1String("0")) break;
                        skipped = idText(quote.value(field));
                    }
                    if (const auto kept = keptIds.constFind(skipped); kept != keptIds.cend()) {
                        bindVariantAt(insert, 16, *kept);
                        for (const auto& field : {QStringLiteral("globalMsgId"), QStringLiteral("msgId")}) {
                            if (idText(quote.value(field)) == skipped) quote.insert(field, *kept);
                        }
                        if (!quote.isEmpty()) {
                            raw.insert(QStringLiteral("quote"), quote);
                            bindVariantAt(insert, 20, encodeRaw(raw));
                        }
                    }
                }
            }
            if (!insert.exec()) {
                result.error = insert.lastErrorText();
                return false;
            }
            if (insert.numRowsAffected() != 1) continue;
            ++added;
            if (table == "messages" && m_ftsAvailable && !(rows.int64At(14) != 0) && !forcedRecall) {
                Models::MessageItem item;
                item.id = rows.textAt(0);
                item.senderName = rows.textAt(2);
                item.text = rows.textAt(3);
                item.senderId = rows.textAt(11);
                indexMessage(item.id, item, insert.lastInsertId().toLongLong());
            }
        }
        if (rows.lastErrorText().isEmpty()) return true;
        result.error = rows.lastErrorText();
        return false;
    };
    if (!merge("conversations", "id,name,last_message,timestamp_str,unread_count,is_online,is_pinned,avatar_url,category,"
               "sender_prefix,last_ts,is_group,is_muted,member_count", result.conversationsAdded)
        || !merge("messages", "id,conv_id,sender_name,text,time_str,is_mine,is_e2ee,reaction,message_type,media_url,"
                  "ts,sender_id,sender_avatar,status,is_recalled,cli_msg_id,quote_msg_id,quote_sender,quote_text,"
                  "is_group,raw,href,file_size,expire_on,seen_uids", result.messagesAdded)) return result;
    commitMerge(result);
    return result;
}

ZaloOfflineStore::MergeResult ZaloOfflineStore::mergeFromSnapshot(const QString& snapshotPath) {
    MergeResult res;
    if (!m_db.isOpen()) {
        res.error = QStringLiteral("database not open");
        return res;
    }
    if (!QFileInfo::exists(snapshotPath)) {
        res.error = QStringLiteral("snapshot missing");
        return res;
    }
    if (!claimMerge(res)) return res;

    Db::Query attach(m_db);
    attach.exec(QStringLiteral("PRAGMA trusted_schema=OFF;"));
    attach.prepare(QStringLiteral("ATTACH DATABASE :path AS imp;"));
    attach.bindValue(QStringLiteral(":path"), snapshotPath);
    if (!attach.exec()) {
        res.error = attach.lastErrorText();
        return res;
    }

    auto cleanupAttach = qScopeGuard([this]() {
        Db::Query det(m_db);
        det.exec(QStringLiteral("DETACH DATABASE imp;"));
    });
    {
        Db::Query check(m_db);
        if (!check.exec(QStringLiteral("PRAGMA imp.quick_check;")) || !check.next()
            || check.textAt(0) != QLatin1String("ok")) {
            res.error = QStringLiteral("imported snapshot failed integrity check");
            return res;
        }
    }

    if (!beginMerge(res)) return res;

    const auto abortMerge = [&](const Db::Query& failed) {
        res.error = failed.lastErrorText();
        m_db.rollback();
        return res;
    };

    const bool hasIsOa = snapshotHasColumn(m_db, QStringLiteral("profiles"), QStringLiteral("is_oa"));
    const bool hasSeenUids = snapshotHasColumn(m_db, QStringLiteral("messages"), QStringLiteral("seen_uids"));
    const bool hasExpireOn = snapshotHasColumn(m_db, QStringLiteral("messages"), QStringLiteral("expire_on"));

    Db::Query q(m_db);
    if (!q.exec(QStringLiteral(
            "INSERT OR IGNORE INTO conversations "
            "(id, name, last_message, timestamp_str, unread_count, is_online, is_pinned, avatar_url, category, "
            "sender_prefix, last_ts, is_group, is_muted, member_count) "
            "SELECT id, name, last_message, timestamp_str, unread_count, is_online, is_pinned, avatar_url, category, "
            "sender_prefix, last_ts, is_group, is_muted, member_count FROM imp.conversations;"))) {
        return abortMerge(q);
    }
    res.conversationsAdded = qMax(0, q.numRowsAffected());

    if (!q.exec(QStringLiteral(
            "INSERT OR IGNORE INTO profiles (id, name, avatar, is_group, member_count, is_friend, is_oa) "
            "SELECT id, name, avatar, is_group, member_count, is_friend, %1 FROM imp.profiles;")
                    .arg(hasIsOa ? QStringLiteral("is_oa") : QStringLiteral("0")))) {
        return abortMerge(q);
    }

    if (!q.exec(QStringLiteral(
            "INSERT OR IGNORE INTO read_points (conv_id, msg_id) SELECT conv_id, msg_id FROM imp.read_points;"))) {
        return abortMerge(q);
    }

    if (snapshotHasTable(m_db, QStringLiteral("message_tombstones"))
        && !q.exec(QStringLiteral(
            "INSERT OR IGNORE INTO message_tombstones (conv_id, msg_id, kind, actor, text, ts) "
            "SELECT conv_id, msg_id, kind, actor, text, ts FROM imp.message_tombstones;"))) {
        return abortMerge(q);
    }

    Db::Query maxRowQ(m_db);
    if (!maxRowQ.exec(QStringLiteral("SELECT COALESCE(MAX(rowid), 0) FROM messages;")) || !maxRowQ.next()) {
        return abortMerge(maxRowQ);
    }
    const qint64 maxRowBefore = maxRowQ.int64At(0);

    const QString placeholderMatch = QStringLiteral(
        "EXISTS (SELECT 1 FROM message_tombstones t WHERE t.conv_id = imp.messages.conv_id "
        "AND t.msg_id = imp.messages.id AND t.actor = imp.messages.sender_id AND t.kind IN ('undo', 'delete'))");
    const QString removedMatch = QStringLiteral(
        "EXISTS (SELECT 1 FROM message_tombstones t WHERE t.conv_id = imp.messages.conv_id "
        "AND t.msg_id = imp.messages.id AND t.actor = imp.messages.sender_id AND t.kind = 'remove')");
    if (!q.exec(QStringLiteral(
            "INSERT OR IGNORE INTO messages "
            "(id, conv_id, sender_name, text, time_str, is_mine, is_e2ee, reaction, message_type, media_url, "
            "ts, sender_id, sender_avatar, status, is_recalled, cli_msg_id, quote_msg_id, quote_sender, "
            "quote_text, is_group, raw, href, file_size, expire_on, seen_uids) "
            "SELECT id, conv_id, sender_name, text, time_str, is_mine, is_e2ee, reaction, message_type, media_url, "
            "ts, sender_id, sender_avatar, status, CASE WHEN %1 THEN 1 ELSE is_recalled END, cli_msg_id, quote_msg_id, "
            "quote_sender, quote_text, is_group, raw, href, file_size, %3, %4 FROM imp.messages "
            "WHERE NOT %2;")
                    .arg(placeholderMatch, removedMatch,
                         hasExpireOn ? QStringLiteral("expire_on") : QStringLiteral("0"),
                         hasSeenUids ? QStringLiteral("seen_uids") : QStringLiteral("''")))) {
        res.error = q.lastErrorText();
        m_db.rollback();
        return res;
    }
    res.messagesAdded = qMax(0, q.numRowsAffected());

    if (hasSeenUids) {
        Db::Query seenQ(m_db);
        if (!seenQ.exec(QStringLiteral(
                "SELECT m.id, coalesce(m.seen_uids, ''), i.seen_uids, m.is_mine, m.status "
                "FROM messages m JOIN imp.messages i ON i.id = m.id "
                "WHERE length(coalesce(i.seen_uids, '')) > 0 AND coalesce(m.seen_uids, '') <> i.seen_uids;"))) {
            return abortMerge(seenQ);
        }
        Db::Query updSeen(m_db);
        updSeen.prepare(QStringLiteral(
            "UPDATE messages SET seen_uids = :seen, "
            "status = CASE WHEN is_mine = 1 AND status IN ('', 'sent', 'delivered') THEN 'seen' ELSE status END "
            "WHERE id = :id;"));
        while (seenQ.next()) {
            const QString id = seenQ.textAt(0);
            const QString localRaw = seenQ.textAt(1);
            const QStringList localUids = localRaw.split(QLatin1Char(','), Qt::SkipEmptyParts);
            const QStringList impUids = seenQ.textAt(2).split(QLatin1Char(','), Qt::SkipEmptyParts);
            const QString merged = mergeSeenUids(localUids, impUids).join(QLatin1Char(','));
            if (merged.isEmpty()) continue;
            const QString localStatus = seenQ.textAt(4);
            const bool upgradeStatus = static_cast<int>(seenQ.int64At(3)) == 1
                                       && (localStatus.isEmpty() || localStatus == QLatin1String("sent")
                                           || localStatus == QLatin1String("delivered"));
            if (merged == localRaw && !upgradeStatus) continue;
            updSeen.bindValue(QStringLiteral(":seen"), merged);
            updSeen.bindValue(QStringLiteral(":id"), id);
            if (!updSeen.exec()) return abortMerge(updSeen);
        }
    }

    if (!q.exec(QStringLiteral(
            "UPDATE messages SET status = 'seen' "
            "WHERE is_mine = 1 AND status IN ('', 'sent', 'delivered') "
            "AND EXISTS (SELECT 1 FROM imp.messages i WHERE i.id = messages.id AND i.status = 'seen');"))) {
        return abortMerge(q);
    }

    if (res.messagesAdded > 0) {
        const QString localPlaceholder = QStringLiteral(
            "EXISTS (SELECT 1 FROM message_tombstones t WHERE t.conv_id = messages.conv_id "
            "AND t.msg_id = messages.id AND t.actor = messages.sender_id AND t.kind IN ('undo', 'delete'))");
        Db::Query forced(m_db);
        forced.prepare(QStringLiteral(
            "UPDATE messages SET text = (SELECT t.text FROM message_tombstones t WHERE t.conv_id = messages.conv_id "
            "AND t.msg_id = messages.id AND t.actor = messages.sender_id AND t.kind IN ('undo', 'delete') LIMIT 1), "
            "message_type = 'text', media_url = '', href = '', file_size = 0, reaction = '' "
            "WHERE rowid > :r AND is_recalled = 1 AND %1;").arg(localPlaceholder));
        forced.bindValue(QStringLiteral(":r"), maxRowBefore);
        if (!forced.exec()) {
            res.error = forced.lastErrorText();
            m_db.rollback();
            return res;
        }
        Db::Query scrubIds(m_db);
        scrubIds.prepare(QStringLiteral("SELECT id FROM messages WHERE rowid > :r AND is_recalled = 1 AND %1;").arg(localPlaceholder));
        scrubIds.bindValue(QStringLiteral(":r"), maxRowBefore);
        if (scrubIds.exec()) {
            while (scrubIds.next()) scrubRecalled(scrubIds.textAt(0));
        }
    }

    if (res.messagesAdded > 0) {
        Db::Query refs(m_db);
        Db::Query scrub(m_db);
        refs.prepare(QStringLiteral(
            "SELECT rowid, media_url, href FROM messages WHERE rowid > :r AND (media_url <> '' OR href <> '');"));
        refs.bindValue(QStringLiteral(":r"), maxRowBefore);
        scrub.prepare(QStringLiteral("UPDATE messages SET media_url = :m, href = :h WHERE rowid = :r;"));
        if (!refs.exec()) {
            res.error = refs.lastErrorText();
            m_db.rollback();
            return res;
        }
        while (refs.next()) {
            const QString media = refs.textAt(1);
            const QString href = refs.textAt(2);
            const QString safeMedia = Network::UrlPolicy::sanitizeRemoteReference(media);
            const QString safeHref = Network::UrlPolicy::sanitizeRemoteReference(href);
            if (safeMedia == media && safeHref == href) continue;
            scrub.bindValue(QStringLiteral(":m"), safeMedia);
            scrub.bindValue(QStringLiteral(":h"), safeHref);
            scrub.bindValue(QStringLiteral(":r"), refs.value(0));
            if (!scrub.exec()) {
                res.error = scrub.lastErrorText();
                m_db.rollback();
                return res;
            }
        }
    }

    if (!q.exec(QStringLiteral(
            "INSERT OR IGNORE INTO reactions (msg_id, uid, icon, ts) "
            "SELECT msg_id, uid, icon, ts FROM imp.reactions;"))
        || !q.exec(QStringLiteral(
            "INSERT OR IGNORE INTO reaction_events (msg_id, uid, icon, event_id, ts) "
            "SELECT msg_id, uid, icon, event_id, ts FROM imp.reaction_events;"))
        || !q.exec(QStringLiteral(
            "INSERT OR IGNORE INTO unread_reactions (conv_id, msg_id, event_id, uid, icon, ts) "
            "SELECT conv_id, msg_id, event_id, uid, icon, ts FROM imp.unread_reactions;"))) {
        return abortMerge(q);
    }

    if (m_ftsAvailable && res.messagesAdded > 0) {
        Db::Query newRows(m_db);
        newRows.prepare(QStringLiteral(
            "SELECT rowid, id, sender_name, text, sender_id, is_recalled FROM messages WHERE rowid > :r;"));
        newRows.bindValue(QStringLiteral(":r"), maxRowBefore);
        if (newRows.exec()) {
            while (newRows.next()) {
                if (static_cast<int>(newRows.int64At(5)) != 0) continue;
                Models::MessageItem item;
                item.id = newRows.textAt(1);
                item.senderName = newRows.textAt(2);
                item.text = newRows.textAt(3);
                item.senderId = newRows.textAt(4);
                indexMessage(item.id, item, newRows.int64At(0));
            }
        }
    }

    commitMerge(res);
    return res;
}

}

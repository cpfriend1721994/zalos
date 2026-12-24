#include "offline_store.h"

#include "offline_store_internal.h"

#include <QDateTime>

namespace Zalos::Core::Offline {

using namespace StoreInternal;

namespace {
constexpr int kMaxTombstones = 10000;
}

void StoreInternal::pruneTombstones(const Db::Database& db) {
    Db::Query q(db);
    q.prepare(QStringLiteral("DELETE FROM message_tombstones WHERE rowid IN (SELECT rowid FROM message_tombstones "
              "ORDER BY ts DESC LIMIT -1 OFFSET :cap);"));
    q.bindValue(QStringLiteral(":cap"), kMaxTombstones);
    q.exec();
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

constexpr int kDeleteChunkRows = 500;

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

}

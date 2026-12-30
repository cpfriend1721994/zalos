#include "offline_store.h"

#include "offline_store_internal.h"

namespace Zalos::Core::Offline {

using namespace StoreInternal;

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

bool ZaloOfflineStore::settleParkedReactions(const QString& parkedId, const QString& msgId, bool keepUnread) {
    if (!m_db.isOpen() || parkedId.isEmpty() || msgId.isEmpty() || parkedId == msgId) return false;
    Db::Query events(m_db);
    events.prepare(QStringLiteral("DELETE FROM reaction_events WHERE msg_id = :p;"));
    events.bindValue(QStringLiteral(":p"), parkedId);
    events.exec();
    bool moved = false;
    if (keepUnread) {
        Db::Query unread(m_db);
        unread.prepare(QStringLiteral("UPDATE OR IGNORE unread_reactions SET msg_id = :m WHERE msg_id = :p;"));
        unread.bindValue(QStringLiteral(":m"), msgId);
        unread.bindValue(QStringLiteral(":p"), parkedId);
        moved = unread.exec() && unread.numRowsAffected() > 0;
    }
    const bool removed = removeUnreadReactions(parkedId);
    return moved || removed;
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
    q.prepare(QStringLiteral("SELECT u.conv_id, u.msg_id, u.event_id, u.uid, u.icon, u.ts, COALESCE(m.ts, u.ts) AS msg_ts, "
              "m.text FROM unread_reactions u LEFT JOIN messages m ON m.id = u.msg_id "
              "ORDER BY u.ts DESC LIMIT :limit;"));
    q.bindValue(QStringLiteral(":limit"), limit);
    if (q.exec()) {
        while (q.next()) {
            out.append({q.textAt(0), {q.textAt(1), q.textAt(2), q.textAt(3), q.textAt(4), q.int64At(5), q.int64At(6)},
                        q.textAt(7)});
        }
    }
    return out;
}

QSet<QString> ZaloOfflineStore::reactedMessageIds(const QStringList& ids) const {
    return m_db.isOpen() ? reactedMessageIds(m_db, ids) : QSet<QString>();
}

QSet<QString> ZaloOfflineStore::reactedMessageIds(const Db::Database& db, const QStringList& ids) {
    QSet<QString> out;
    selectInChunks(db, QStringLiteral("SELECT DISTINCT msg_id FROM reaction_events WHERE msg_id IN ("), QStringLiteral(");"), ids,
                   [&out](const Db::Query& row) { out.insert(row.textAt(0)); });
    return out;
}

bool ZaloOfflineStore::setMessageReaction(const QString& msgId, const QString& summary) {
    if (!m_db.isOpen() || msgId.isEmpty()) return false;
    Db::Query& q = Db::cached(m_setMessageReactionQuery, m_db, QStringLiteral("UPDATE messages SET reaction = :r WHERE id = :id;"));
    q.bindValue(QStringLiteral(":r"), summary);
    q.bindValue(QStringLiteral(":id"), msgId);
    return q.exec();
}

}

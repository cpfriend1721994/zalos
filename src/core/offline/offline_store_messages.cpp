#include "offline_store.h"

#include "offline_store_internal.h"
#include "../network/url_policy.h"

#include <QDateTime>

#include <algorithm>
#include <limits>

namespace Zalos::Core::Offline {

using namespace StoreInternal;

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

QVector<ZaloOfflineStore::ReadTail> ZaloOfflineStore::readTailsAt(const QString& dbPath,
                                                                const QVector<QPair<QString, qint64>>& queries,
                                                                int incomingLimit) {
    constexpr int kWindowRows = 200;
    QVector<ReadTail> out;
    WorkerConnection conn(dbPath, false);
    if (!conn.db().isOpen()) return out;
    const QString window = QStringLiteral(
        "(SELECT id, cli_msg_id, sender_id, message_type, ts, is_mine, is_recalled, raw, rowid AS r FROM messages "
        "WHERE conv_id = ?1 AND ts <= ?2 AND (expire_on = 0 OR expire_on > ?3) ORDER BY ts DESC, rowid DESC LIMIT ?4) "
        "WHERE id <> '' AND id NOT GLOB '*[^0-9]*'");
    Db::Query newest(conn.db());
    Db::Query incoming(conn.db());
    if (!newest.prepare(QStringLiteral("SELECT COALESCE(MAX(CAST(id AS INTEGER)), 0) FROM %1;").arg(window))
        || !incoming.prepare(QStringLiteral("SELECT id, cli_msg_id, sender_id, message_type, ts, raw FROM %1 "
                                            "AND is_mine = 0 AND is_recalled = 0 ORDER BY ts DESC, r DESC LIMIT ?5;")
                                 .arg(window))) {
        return out;
    }
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    out.reserve(queries.size());
    for (const auto& query : queries) {
        const QString& convId = query.first;
        const qint64 upTo = query.second > 0 ? query.second : std::numeric_limits<qint64>::max();
        const auto bindWindow = [&](Db::Query& q) {
            bindNullableText(q, 1, convId);
            q.bindInt64(2, upTo);
            q.bindInt64(3, now);
            q.bindInt64(4, kWindowRows);
        };
        ReadTail tail;
        tail.convId = convId;
        bindWindow(newest);
        if (newest.exec() && newest.next()) tail.newest = static_cast<qulonglong>(newest.int64At(0));
        newest.finish();
        if (incomingLimit > 0) {
            bindWindow(incoming);
            incoming.bindInt64(5, incomingLimit);
            if (incoming.exec()) {
                while (incoming.next()) {
                    Models::MessageItem item;
                    item.id = incoming.textAt(0);
                    item.cliMsgId = incoming.textAt(1);
                    item.senderId = incoming.textAt(2);
                    item.messageType = incoming.textAt(3);
                    item.ts = incoming.int64At(4);
                    const QJsonObject raw = decodeRaw(incoming.value(5));
                    if (!raw.isEmpty()) tail.raws.insert(item.id, raw);
                    tail.incoming.append(item);
                }
            }
            incoming.finish();
            std::reverse(tail.incoming.begin(), tail.incoming.end());
        }
        out.append(tail);
    }
    return out;
}

qint64 StoreInternal::messageTsOn(const Db::Database& db, const QString& msgId, QString* convId) {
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

int StoreInternal::countMessagesBetweenOn(const Db::Database& db, const QString& convId, qint64 fromTs, qint64 toTs) {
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
    q.prepare(QString::fromLatin1(kSqlMarkDirectSeen));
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

QVector<Models::MessageItem> StoreInternal::loadMessagesOn(const Db::Database& db, const QString& convId, QHash<QString, QJsonObject>* raws, int limit, qint64 beforeTs, bool* ok) {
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
        if (ok) *ok = true;
        while (q.next()) list.append(reader.read(q, raws));
    }
    return list;
}

QVector<Models::MessageItem> ZaloOfflineStore::loadMessages(const QString& convId, QHash<QString, QJsonObject>* raws,
                                                            int limit, qint64 beforeTs) {
    return loadMessagesOn(m_db, convId, raws, limit, beforeTs);
}

ZaloOfflineStore::MessagePage ZaloOfflineStore::readPageAt(const QString& dbPath, const QString& convId, qint64 beforeTs,
                                                           int limit) {
    MessagePage page;
    const Db::Database db = Db::Database::open(dbPath, Db::OpenMode::ReadOnly);
    page.rows = loadMessagesOn(db, convId, &page.raws, limit, beforeTs, &page.ok);
    return page;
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

int StoreInternal::countIncomingAfterOn(const Db::Database& db, const QString& convId, qulonglong readPoint) {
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
    if (!q.exec(QString::fromLatin1(kSqlUnreadRaws))) {
        return out;
    }
    while (q.next()) {
        const QString convId = q.textAt(0);
        if (out.contains(convId)) continue;
        if (matches(decodeRaw(q.value(1)))) out.insert(convId);
    }
    return out;
}

}

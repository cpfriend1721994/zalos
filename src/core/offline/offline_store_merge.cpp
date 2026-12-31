#include "offline_store.h"

#include "offline_store_internal.h"
#include "base/json_view.h"
#include "base/url_policy.h"

#include <QDeadlineTimer>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QScopeGuard>
#include <functional>
#include <limits>

namespace Zalos::Core::Offline {

using namespace StoreInternal;

namespace {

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

QString storedOwner(const Db::Database& db) {
    Db::Query q(db);
    return q.exec(QStringLiteral("SELECT value FROM meta WHERE key = 'owner_uid';")) && q.next() ? q.textAt(0) : QString();
}

}

bool ZaloOfflineStore::flushBatch() {
    if (!m_db.isOpen()) return false;
    if (m_batchDepth == 0) return true;
    if (!m_db.commit()) return false;
    if (!beginWriteTransaction()) m_batchDepth = 0;
    return true;
}

bool ZaloOfflineStore::snapshotTo(const QString& destPath) {
    return !destPath.isEmpty() && flushBatch() && snapshotAt(m_dbPath, destPath);
}

bool ZaloOfflineStore::snapshotAt(const QString& dbPath, const QString& destPath, const QString& owner) {
    if (destPath.isEmpty()) return false;
    QFile::remove(destPath);
    {
        WorkerConnection source(dbPath, true);
        if (!source.db().isOpen()) return false;
        Db::Query q(source.db());
        q.prepare(QStringLiteral("VACUUM INTO :path;"));
        q.bindValue(QStringLiteral(":path"), destPath);
        if (!q.exec()) return false;
    }
    Db::Database copy = Db::Database::open(destPath, Db::OpenMode::ReadWrite);
    if (!copy.isOpen()) return false;
    copy.applyOptions({});
    const QString holder = storedOwner(copy);
    if (!owner.isEmpty() && holder != owner) return false;
    Db::Query q(copy);
    q.prepare(QStringLiteral("DELETE FROM friend_book WHERE owner <> ?1;"));
    q.bindText(1, holder);
    q.exec();
    q.finish();
    const bool indexed = q.exec(QStringLiteral("SELECT 1 FROM sqlite_master WHERE name = 'messages_fts';")) && q.next();
    q.finish();
    return !indexed || (q.exec(QStringLiteral("INSERT INTO messages_fts(messages_fts) VALUES('optimize');"))
                        && q.exec(QStringLiteral("VACUUM;")));
}

namespace {
ZaloOfflineStore::ExportSummary readExportSummary(const Db::Database& db, const QString& dbPath) {
    ZaloOfflineStore::ExportSummary out;
    if (!dbPath.isEmpty()) out.dbBytes = QFileInfo(dbPath).size();
    Db::Query mc(db);
    if (mc.exec(QStringLiteral("SELECT COUNT(*) FROM messages;")) && mc.next()) out.messageCount = static_cast<int>(mc.int64At(0));
    Db::Query cc(db);
    if (cc.exec(QStringLiteral("SELECT COUNT(*) FROM conversations;")) && cc.next()) out.conversationCount = static_cast<int>(cc.int64At(0));
    return out;
}
}

ZaloOfflineStore::ExportSummary ZaloOfflineStore::exportSummaryAt(const QString& dbPath) {
    if (dbPath.isEmpty() || !QFileInfo::exists(dbPath)) return {};
    Db::Database db = Db::Database::open(dbPath, Db::OpenMode::ReadOnly);
    if (db.isOpen()) db.applyOptions({});
    return db.isOpen() ? readExportSummary(db, dbPath) : ExportSummary{};
}

void ZaloOfflineStore::keepArchivedAttachment(const Models::MessageItem& stored, Models::MessageItem* rebuilt,
                                              const ArchivedFn& archived) {
    if (!archived || !rebuilt) return;
    auto keep = [&](const QString& storedUrl, const QString& currentUrl) -> std::optional<QString> {
        if (storedUrl.isEmpty() || storedUrl == currentUrl) return std::nullopt;
        if (!archived(storedUrl) || (!currentUrl.isEmpty() && archived(currentUrl))) return std::nullopt;
        return storedUrl;
    };
    if (const auto keptHref = keep(stored.href(), rebuilt->href())) rebuilt->setHref(*keptHref);
    if (stored.fileSize() > 0 && !stored.href().isEmpty() && rebuilt->href() == stored.href() && archived(stored.href()))
        rebuilt->setFileSize(stored.fileSize());
    if (const auto keptMedia = keep(stored.mediaUrl(), rebuilt->mediaUrl())) rebuilt->setMediaUrl(*keptMedia);
}

bool ZaloOfflineStore::restoreAttachment(const AttachmentCandidate& candidate) {
    const QString mediaUrl = UrlPolicy::sanitizeRemoteReference(candidate.mediaUrl);
    const QString href = UrlPolicy::sanitizeRemoteReference(candidate.href);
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

class ZaloOfflineStore::MergeRun {
public:
    MergeRun(ZaloOfflineStore* store, const MergeOptions& options, MergeResult& result)
        : m_store(store), m_options(options), m_result(result), m_rows(qMax(1, options.chunkRows)) {}
    ~MergeRun() { rollback(); }
    MergeRun(const MergeRun&) = delete;
    MergeRun& operator=(const MergeRun&) = delete;

    bool begin() {
        const QDeadlineTimer deadline(m_started ? kMergeRetryMs : kMergeFirstWaitMs);
        for (;;) {
            if (stopRequested()) return false;
            if (m_store->beginWriteTransaction()) break;
            if (m_options.background && !deadline.hasExpired()) continue;
            m_result.busy = true;
            return fail(QStringLiteral("cannot begin transaction"));
        }
        m_open = true;
        if (!m_options.owner.isEmpty() && storedOwner(m_store->m_db) != m_options.owner) {
            rollback();
            m_result.cancelled = true;
            return fail(QStringLiteral("account changed"));
        }
        m_started = true;
        m_slice.start();
        return true;
    }

    bool commit() {
        m_open = false;
        if (!m_store->m_db.commit()) {
            const QString error = m_store->m_db.lastErrorText();
            m_store->m_db.rollback();
            return fail(error);
        }
        const qint64 spent = qMax<qint64>(1, m_slice.elapsed());
        m_rows = qBound(kMergeMinRows, int(m_rows * kMergeSliceMs / spent), kMergeMaxRows);
        if (m_options.background) leaveWriteGap();
        return true;
    }

    void rollback() {
        if (m_open) m_store->m_db.rollback();
        m_open = false;
    }

    bool fail(const QString& error) {
        rollback();
        if (m_result.error.isEmpty()) m_result.error = error;
        return false;
    }

    bool fail(const Db::Query& query) { return fail(query.lastErrorText()); }

    bool nextSlice() { return m_slice.elapsed() < kMergeSliceMs || (commit() && begin()); }
    int rows() const { return m_rows; }
    MergeResult& result() { return m_result; }

    void setTotal(qint64 total) { m_total = total; }
    void advance(qint64 rows) {
        m_done += rows;
        if (m_options.progress && m_total > 0) m_options.progress(qMin(1.0, qreal(m_done) / qreal(m_total)));
    }

private:
    static constexpr int kMergeSliceMs = 20;
    static constexpr int kMergePauseMs = 5;
    static constexpr int kMergeMinRows = 20;
    static constexpr int kMergeMaxRows = 4000;
    static constexpr int kMergeFirstWaitMs = 5000;
    static constexpr int kMergeRetryMs = 60000;

    void leaveWriteGap() const {
        const QDeadlineTimer gap(kMergePauseMs);
        while (!gap.hasExpired() && !(m_options.cancel && m_options.cancel->load()))
            Db::Database::waitForWriteTurn(int(gap.remainingTime()));
    }

    bool stopRequested() {
        if (!m_options.cancel || !m_options.cancel->load()) return false;
        m_result.cancelled = true;
        fail(QStringLiteral("cancelled"));
        return true;
    }

    ZaloOfflineStore* m_store;
    const MergeOptions& m_options;
    MergeResult& m_result;
    QElapsedTimer m_slice;
    int m_rows;
    qint64 m_total{0};
    qint64 m_done{0};
    bool m_open{false};
    bool m_started{false};
};

ZaloOfflineStore::MergeResult ZaloOfflineStore::mergePcSnapshot(const QString& snapshotPath,
                                                                const MergeOptions& options) {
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
    if (!claimMerge(result)) return result;
    MergeRun run(this, options, result);
    if (check.exec(QStringLiteral("SELECT COUNT(*) FROM messages;")) && check.next()) run.setTotal(check.int64At(0));
    check.finish();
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
        const bool isMessages = (table == QLatin1String("messages"));
        struct ExistingRow {
            QString id;
            QString messageType;
            bool isRecalled{false};
            QString mediaUrl;
            QString href;
        };
        QHash<QString, QString> keptIds;
        QHash<QString, ExistingRow> existingByStagedId;
        if (isMessages) {
            Db::Query staged(source);
            Db::Query lookup(m_db);
            if (!staged.exec(QStringLiteral("SELECT id, conv_id, cli_msg_id, sender_id FROM messages "
                                            "WHERE cli_msg_id NOT IN ('', '0')"))
                || !lookup.prepare(QStringLiteral("SELECT id, message_type, is_recalled, media_url, href FROM messages "
                                                  "WHERE conv_id = ? AND cli_msg_id = ? "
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
                if (lookup.next()) {
                    const QString stagedId = staged.textAt(0);
                    const QString existingId = lookup.textAt(0);
                    if (existingId != stagedId) keptIds.insert(stagedId, existingId);
                    existingByStagedId.insert(stagedId, ExistingRow{
                        existingId, lookup.textAt(1), lookup.int64At(2) != 0, lookup.textAt(3), lookup.textAt(4)
                    });
                }
                lookup.finish();
            }
        }
        if (!run.begin()) return false;
        while (rows.next()) {
            if (!run.nextSlice()) return false;
            if (isMessages) run.advance(1);
            Tombstone tomb;
            if (isMessages) {
                tomb = tombstoneFor(rows.textAt(1), rows.textAt(0), rows.textAt(11));
                if (tomb.kind == QLatin1String("remove")) continue;
                const QString cli = rows.textAt(15);
                if (!cli.isEmpty() && cli != QLatin1String("0")) {
                    const auto knownIt = existingByStagedId.constFind(rows.textAt(0));
                    if (knownIt != existingByStagedId.cend()) {
                        const ExistingRow& known = knownIt.value();
                        static const QSet<QString> attachmentTypes{QStringLiteral("image"), QStringLiteral("video"),
                                                                   QStringLiteral("file"), QStringLiteral("voice")};
                        const QString type = rows.textAt(8);
                        if (known.id != rows.textAt(0) && known.messageType == type
                            && attachmentTypes.contains(type) && !known.isRecalled && !(rows.int64At(14) != 0)) {
                            result.attachments.append({rows.textAt(1), type, known.id,
                                                       rows.textAt(0),
                                                       known.mediaUrl, known.href,
                                                       UrlPolicy::sanitizeRemoteReference(rows.textAt(9)),
                                                       UrlPolicy::sanitizeRemoteReference(rows.textAt(21)),
                                                       rows.int64At(22)});
                        }
                        continue;
                    }
                }
            }
            for (qsizetype column = 0; column < names.size(); ++column) bindVariantAt(insert, int(column), rows.value(int(column)));
            const bool forcedRecall = table == "messages" && !tomb.kind.isEmpty() && !(rows.int64At(14) != 0);
            if (table == "messages") {
                bindVariantAt(insert, 9, UrlPolicy::sanitizeRemoteReference(rows.textAt(9)));
                bindVariantAt(insert, 21, UrlPolicy::sanitizeRemoteReference(rows.textAt(21)));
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
                    const QString skipped = rows.textAt(16);
                    if (!skipped.isEmpty() && skipped != QLatin1String("0")) {
                        if (const auto kept = keptIds.constFind(skipped); kept != keptIds.cend()) {
                            bindVariantAt(insert, 16, *kept);
                            QJsonObject raw = decodeRaw(rows.value(20));
                            QJsonObject quote = raw.value(QStringLiteral("quote")).toObject();
                            auto idText = [](const QJsonValue& value) { return Zalos::Core::jsonIdText(value); };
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
        return rows.lastErrorText().isEmpty() ? run.commit() : run.fail(rows);
    };
    if (!merge("conversations", "id,name,last_message,timestamp_str,unread_count,is_online,is_pinned,avatar_url,category,"
               "sender_prefix,last_ts,is_group,is_muted,member_count", result.conversationsAdded)
        || !merge("messages", "id,conv_id,sender_name,text,time_str,is_mine,is_e2ee,reaction,message_type,media_url,"
                  "ts,sender_id,sender_avatar,status,is_recalled,cli_msg_id,quote_msg_id,quote_sender,quote_text,"
                  "is_group,raw,href,file_size,expire_on,seen_uids", result.messagesAdded)) return result;
    result.ok = true;
    return result;
}

bool ZaloOfflineStore::mergeByRowid(MergeRun& run, const QString& table,
                                    const std::function<bool(const QString& range)>& work) {
    qint64 after = std::numeric_limits<qint64>::min();
    for (;;) {
        qint64 upTo = 0;
        const int limit = run.rows();
        int rows = 0;
        {
            Db::Query bounds(m_db);
            bounds.prepare(QStringLiteral("SELECT MAX(rowid), COUNT(*) FROM "
                                          "(SELECT rowid FROM imp.%1 WHERE rowid > :after ORDER BY rowid LIMIT :limit);").arg(table));
            bounds.bindValue(QStringLiteral(":after"), after);
            bounds.bindValue(QStringLiteral(":limit"), limit);
            if (!bounds.exec() || !bounds.next()) return run.fail(bounds);
            upTo = bounds.int64At(0);
            rows = static_cast<int>(bounds.int64At(1));
        }
        if (rows == 0) return true;
        const QString range = QStringLiteral("BETWEEN %1 AND %2").arg(after + 1).arg(upTo);
        if (!run.begin() || !work(range) || !run.commit()) return false;
        after = upTo;
        if (rows < limit) return true;
    }
}

bool ZaloOfflineStore::mergeMessageChunk(MergeRun& run, const QString& range, bool hasSeenUids, bool hasExpireOn) {
    Db::Query q(m_db);
    if (!q.exec(QStringLiteral("SELECT COALESCE(MAX(rowid), 0) FROM messages;")) || !q.next()) return run.fail(q);
    const qint64 maxRowBefore = q.int64At(0);
    q.finish();

    const QString importedTombstone = QStringLiteral(
        "EXISTS (SELECT 1 FROM message_tombstones t WHERE t.conv_id = i.conv_id "
        "AND t.msg_id = i.id AND t.actor = i.sender_id AND t.kind IN (%1))");
    if (!q.exec(QStringLiteral(
            "INSERT OR IGNORE INTO messages "
            "(id, conv_id, sender_name, text, time_str, is_mine, is_e2ee, reaction, message_type, media_url, "
            "ts, sender_id, sender_avatar, status, is_recalled, cli_msg_id, quote_msg_id, quote_sender, "
            "quote_text, is_group, raw, href, file_size, expire_on, seen_uids) "
            "SELECT id, conv_id, sender_name, text, time_str, is_mine, is_e2ee, reaction, message_type, media_url, "
            "ts, sender_id, sender_avatar, status, CASE WHEN %1 THEN 1 ELSE is_recalled END, cli_msg_id, quote_msg_id, "
            "quote_sender, quote_text, is_group, raw, href, file_size, %3, %4 FROM imp.messages i "
            "WHERE i.rowid %5 AND NOT %2;")
                    .arg(importedTombstone.arg(QStringLiteral("'undo', 'delete'")),
                         importedTombstone.arg(QStringLiteral("'remove'")),
                         hasExpireOn ? QStringLiteral("expire_on") : QStringLiteral("0"),
                         hasSeenUids ? QStringLiteral("seen_uids") : QStringLiteral("''"), range)))
        return run.fail(q);
    const int added = qMax(0, q.numRowsAffected());

    if (hasSeenUids) {
        Db::Query seenQ(m_db);
        if (!seenQ.exec(QStringLiteral(
                "SELECT m.id, coalesce(m.seen_uids, ''), i.seen_uids, m.is_mine, m.status "
                "FROM imp.messages i CROSS JOIN messages m ON m.id = i.id "
                "WHERE i.rowid %1 AND length(coalesce(i.seen_uids, '')) > 0 AND coalesce(m.seen_uids, '') <> i.seen_uids;").arg(range)))
            return run.fail(seenQ);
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
            if (!updSeen.exec()) return run.fail(updSeen);
        }
    }

    if (!q.exec(QStringLiteral(
            "UPDATE messages SET status = 'seen' "
            "WHERE is_mine = 1 AND status IN ('', 'sent', 'delivered') "
            "AND id IN (SELECT id FROM imp.messages WHERE rowid %1 AND status = 'seen');").arg(range)))
        return run.fail(q);

    if (added == 0) return true;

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
    if (!forced.exec()) return run.fail(forced);
    Db::Query scrubIds(m_db);
    scrubIds.prepare(QStringLiteral("SELECT id FROM messages WHERE rowid > :r AND is_recalled = 1 AND %1;").arg(localPlaceholder));
    scrubIds.bindValue(QStringLiteral(":r"), maxRowBefore);
    if (!scrubIds.exec()) return run.fail(scrubIds);
    while (scrubIds.next()) scrubRecalled(scrubIds.textAt(0));

    Db::Query refs(m_db);
    Db::Query scrub(m_db);
    refs.prepare(QStringLiteral(
        "SELECT rowid, media_url, href FROM messages WHERE rowid > :r AND (media_url <> '' OR href <> '');"));
    refs.bindValue(QStringLiteral(":r"), maxRowBefore);
    scrub.prepare(QStringLiteral("UPDATE messages SET media_url = :m, href = :h WHERE rowid = :r;"));
    if (!refs.exec()) return run.fail(refs);
    while (refs.next()) {
        const QString media = refs.textAt(1);
        const QString href = refs.textAt(2);
        const QString safeMedia = UrlPolicy::sanitizeRemoteReference(media);
        const QString safeHref = UrlPolicy::sanitizeRemoteReference(href);
        if (safeMedia == media && safeHref == href) continue;
        scrub.bindValue(QStringLiteral(":m"), safeMedia);
        scrub.bindValue(QStringLiteral(":h"), safeHref);
        scrub.bindValue(QStringLiteral(":r"), refs.value(0));
        if (!scrub.exec()) return run.fail(scrub);
    }

    if (m_ftsAvailable) {
        Db::Query newRows(m_db);
        newRows.prepare(QStringLiteral(
            "SELECT rowid, id, sender_name, text, sender_id FROM messages WHERE rowid > :r AND is_recalled = 0;"));
        newRows.bindValue(QStringLiteral(":r"), maxRowBefore);
        if (!newRows.exec()) return run.fail(newRows);
        while (newRows.next()) {
            Models::MessageItem item;
            item.id = newRows.textAt(1);
            item.senderName = newRows.textAt(2);
            item.text = newRows.textAt(3);
            item.senderId = newRows.textAt(4);
            indexMessage(item.id, item, newRows.int64At(0));
        }
    }
    run.result().messagesAdded += added;
    return true;
}

bool ZaloOfflineStore::mergeFriendBook(MergeRun& run) {
    const QString table = QStringLiteral("friend_book");
    const bool hasNotes = snapshotHasColumn(m_db, table, QStringLiteral("note"));
    const QString extras = hasNotes ? QStringLiteral("note, remind_days, remind_from, remind_shown") : QStringLiteral("'', 0, 0, 0");
    return mergeByRowid(run, table, [&](const QString& range) {
        Db::Query q(m_db);
        return q.exec(QStringLiteral("INSERT INTO friend_book (owner, uid, is_close, quiet_ts, note, remind_days, remind_from, remind_shown) "
                                     "SELECT owner, uid, is_close, quiet_ts, %1 FROM imp.friend_book WHERE rowid %2 "
                                     "ON CONFLICT (owner, uid) DO UPDATE SET "
                                     "note = CASE WHEN note = '' THEN excluded.note ELSE note END, "
                                     "remind_from = CASE WHEN remind_days = 0 THEN excluded.remind_from ELSE remind_from END, "
                                     "remind_shown = CASE WHEN remind_days = 0 THEN excluded.remind_shown ELSE remind_shown END, "
                                     "remind_days = CASE WHEN remind_days = 0 THEN excluded.remind_days ELSE remind_days END;")
                          .arg(extras, range)) || run.fail(q);
    });
}

ZaloOfflineStore::MergeResult ZaloOfflineStore::mergeFromSnapshot(const QString& snapshotPath, const MergeOptions& options) {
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
    qint64 total = 0;
    {
        Db::Query check(m_db);
        if (!check.exec(QStringLiteral("PRAGMA imp.quick_check;")) || !check.next()
            || check.textAt(0) != QLatin1String("ok")) {
            res.error = QStringLiteral("imported snapshot failed integrity check");
            return res;
        }
        if (check.exec(QStringLiteral("SELECT COUNT(*) FROM imp.messages;")) && check.next()) total = check.int64At(0);
    }

    const bool hasIsOa = snapshotHasColumn(m_db, QStringLiteral("profiles"), QStringLiteral("is_oa"));
    const bool hasSeenUids = snapshotHasColumn(m_db, QStringLiteral("messages"), QStringLiteral("seen_uids"));
    const bool hasExpireOn = snapshotHasColumn(m_db, QStringLiteral("messages"), QStringLiteral("expire_on"));

    MergeRun run(this, options, res);
    run.setTotal(total);
    const auto copyRows = [&](const QString& table, const QString& columns, const QString& values, int* added = nullptr) {
        return mergeByRowid(run, table, [&](const QString& range) {
            Db::Query q(m_db);
            if (!q.exec(QStringLiteral("INSERT OR IGNORE INTO %1 (%2) SELECT %3 FROM imp.%1 WHERE rowid %4;")
                            .arg(table, columns, values, range)))
                return run.fail(q);
            if (added) *added += qMax(0, q.numRowsAffected());
            return true;
        });
    };
    const auto copyColumns = [&](const QString& table, const QString& columns, int* added = nullptr) {
        return copyRows(table, columns, columns, added);
    };

    const QString profileColumns = QStringLiteral("id, name, avatar, is_group, member_count, is_friend, ");
    if (!copyColumns(QStringLiteral("conversations"),
                     QStringLiteral("id, name, last_message, timestamp_str, unread_count, is_online, is_pinned, avatar_url, category, "
                                    "sender_prefix, last_ts, is_group, is_muted, member_count"), &res.conversationsAdded)
        || !copyRows(QStringLiteral("profiles"), profileColumns + QStringLiteral("is_oa"),
                     profileColumns + (hasIsOa ? QStringLiteral("is_oa") : QStringLiteral("0")))
        || !copyColumns(QStringLiteral("read_points"), QStringLiteral("conv_id, msg_id")))
        return res;
    if (snapshotHasTable(m_db, QStringLiteral("message_tombstones"))
        && !copyColumns(QStringLiteral("message_tombstones"), QStringLiteral("conv_id, msg_id, kind, actor, text, ts")))
        return res;
    if (!mergeByRowid(run, QStringLiteral("messages"), [&](const QString& range) {
            const int limit = run.rows();
            if (!mergeMessageChunk(run, range, hasSeenUids, hasExpireOn)) return false;
            run.advance(limit);
            return true;
        }))
        return res;
    if (!copyColumns(QStringLiteral("reactions"), QStringLiteral("msg_id, uid, icon, ts"))
        || !copyColumns(QStringLiteral("reaction_events"), QStringLiteral("msg_id, uid, icon, event_id, ts"))
        || !copyColumns(QStringLiteral("unread_reactions"), QStringLiteral("conv_id, msg_id, event_id, uid, icon, ts")))
        return res;
    if (snapshotHasTable(m_db, QStringLiteral("friend_book")) && !mergeFriendBook(run)) return res;
    res.ok = true;
    return res;
}

}

#include "offline_backfill.h"

#include "offline_store.h"
#include "../models/text_fold.h"

#include <QDebug>
#include <QFileInfo>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QUuid>
#include <QVector>

#include <utility>

namespace Zalos::Core::Offline {

namespace {

enum class StepStatus { Done, Interrupted, Failed };

struct ChunkedStep {
    const char* cursorKey;
    const char* doneKey;
    const char* doneValue;
    bool (*work)(QSqlDatabase& db, qint64 after, qint64 upTo, bool fresh);
};

bool reportFailure(const QSqlQuery& query) {
    qWarning().noquote() << "offline maintenance step failed:" << query.lastError().databaseText();
    return false;
}

bool finishRead(const QSqlQuery& query) {
    return !query.lastError().isValid() || reportFailure(query);
}

bool execPrepared(QSqlQuery& query) {
    return query.exec() || reportFailure(query);
}

bool runStatement(QSqlDatabase& db, const char* sql) {
    QSqlQuery query(db);
    return query.exec(QString::fromLatin1(sql)) || reportFailure(query);
}

bool readMeta(QSqlDatabase& db, const char* key, QString* value) {
    QSqlQuery query(db);
    query.prepare(QStringLiteral("SELECT value FROM meta WHERE key = :k;"));
    query.bindValue(QStringLiteral(":k"), QString::fromLatin1(key));
    if (!query.exec()) return reportFailure(query);
    *value = query.next() ? query.value(0).toString() : QString();
    return finishRead(query);
}

bool writeMeta(QSqlDatabase& db, const char* key, const QString& value) {
    QSqlQuery query(db);
    query.prepare(QStringLiteral("INSERT INTO meta (key, value) VALUES (:k, :v) "
                                 "ON CONFLICT(key) DO UPDATE SET value = excluded.value;"));
    query.bindValue(QStringLiteral(":k"), QString::fromLatin1(key));
    query.bindValue(QStringLiteral(":v"), value);
    return execPrepared(query);
}

bool finishTransaction(QSqlDatabase& db, bool ok) {
    if (ok && runStatement(db, "COMMIT;")) return true;
    runStatement(db, "ROLLBACK;");
    return false;
}

bool chunkBounds(QSqlDatabase& db, qint64 after, int limit, qint64* upTo, int* rows) {
    QSqlQuery query(db);
    query.prepare(QStringLiteral("SELECT MAX(rowid), COUNT(*) FROM "
                                 "(SELECT rowid FROM messages WHERE rowid > :after ORDER BY rowid LIMIT :limit);"));
    query.bindValue(QStringLiteral(":after"), after);
    query.bindValue(QStringLiteral(":limit"), limit);
    if (!query.exec()) return reportFailure(query);
    if (!query.next()) return reportFailure(query);
    *upTo = query.value(0).isNull() ? after : query.value(0).toLongLong();
    *rows = query.value(1).toInt();
    return true;
}

bool cleanMediaLabels(QSqlDatabase& db, qint64 after, qint64 upTo, bool) {
    QSqlQuery query(db);
    query.prepare(QStringLiteral("UPDATE messages SET text = '' WHERE rowid > :after AND rowid <= :upTo "
                                 "AND message_type IN ('image', 'sticker', 'video') "
                                 "AND trim(text) LIKE '[%]' AND length(trim(text)) <= 26;"));
    query.bindValue(QStringLiteral(":after"), after);
    query.bindValue(QStringLiteral(":upTo"), upTo);
    return execPrepared(query);
}

bool reparseExpiry(QSqlDatabase& db, qint64 after, qint64 upTo, bool) {
    struct Update {
        qint64 rowid;
        qint64 expireOn;
    };
    QVector<Update> updates;
    {
        QSqlQuery read(db);
        read.prepare(QStringLiteral("SELECT rowid, raw, ts, expire_on FROM messages "
                                    "WHERE rowid > :after AND rowid <= :upTo AND raw IS NOT NULL AND length(raw) > 0 "
                                    "ORDER BY rowid;"));
        read.bindValue(QStringLiteral(":after"), after);
        read.bindValue(QStringLiteral(":upTo"), upTo);
        if (!read.exec()) return reportFailure(read);
        while (read.next()) {
            const qint64 expireOn = ZaloOfflineStore::expiryOf(ZaloOfflineStore::decodeRaw(read.value(1)),
                                                               read.value(2).toLongLong());
            if (expireOn != read.value(3).toLongLong()) updates.append({read.value(0).toLongLong(), expireOn});
        }
        if (!finishRead(read)) return false;
    }
    QSqlQuery write(db);
    if (!write.prepare(QStringLiteral("UPDATE messages SET expire_on = :expireOn WHERE rowid = :rowid;")))
        return reportFailure(write);
    for (const auto& update : updates) {
        write.bindValue(QStringLiteral(":expireOn"), update.expireOn);
        write.bindValue(QStringLiteral(":rowid"), update.rowid);
        if (!write.exec()) return reportFailure(write);
    }
    return true;
}

bool indexChunk(QSqlDatabase& db, qint64 after, qint64 upTo, bool) {
    struct Row {
        qint64 rowid;
        QString body;
        bool indexed;
    };
    QVector<Row> rows;
    {
        QSqlQuery read(db);
        read.prepare(QStringLiteral("SELECT rowid, text, (is_recalled = 0 AND message_type <> 'system' AND length(text) > 0) "
                                    "FROM messages WHERE rowid > :after AND rowid <= :upTo ORDER BY rowid;"));
        read.bindValue(QStringLiteral(":after"), after);
        read.bindValue(QStringLiteral(":upTo"), upTo);
        if (!read.exec()) return reportFailure(read);
        while (read.next()) {
            const bool indexed = read.value(2).toBool();
            rows.append({read.value(0).toLongLong(),
                         indexed ? Models::foldForSearch(read.value(1).toString()) : QString(), indexed});
        }
        if (!finishRead(read)) return false;
    }
    QSqlQuery upsert(db);
    if (!upsert.prepare(QStringLiteral("INSERT OR REPLACE INTO messages_fts (rowid, body) VALUES (:rowid, :body);")))
        return reportFailure(upsert);
    QSqlQuery remove(db);
    if (!remove.prepare(QStringLiteral("DELETE FROM messages_fts WHERE rowid = :rowid;"))) return reportFailure(remove);
    for (const auto& row : rows) {
        QSqlQuery& statement = row.indexed ? upsert : remove;
        statement.bindValue(QStringLiteral(":rowid"), row.rowid);
        if (row.indexed) statement.bindValue(QStringLiteral(":body"), row.body);
        if (!statement.exec()) return reportFailure(statement);
    }
    return true;
}

bool dedupCliMessages(QSqlDatabase& db, qint64 after, qint64 upTo, bool) {
    QSqlQuery query(db);
    query.prepare(QStringLiteral(
        "DELETE FROM messages WHERE rowid IN ("
        "SELECT m1.rowid FROM messages m1 "
        "JOIN messages m2 ON m1.conv_id = m2.conv_id AND m1.cli_msg_id = m2.cli_msg_id "
        "AND m1.cli_msg_id IS NOT NULL AND m1.cli_msg_id <> '' AND m1.cli_msg_id <> '0' AND m2.rowid <> m1.rowid "
        "WHERE m1.rowid > :after AND m1.rowid <= :upTo AND ("
        "(m1.id LIKE 'local-%' AND m2.id NOT LIKE 'local-%') "
        "OR ((m1.id LIKE 'local-%') = (m2.id LIKE 'local-%') AND m1.rowid < m2.rowid)));"));
    query.bindValue(QStringLiteral(":after"), after);
    query.bindValue(QStringLiteral(":upTo"), upTo);
    return execPrepared(query);
}

bool reencodeRawChunk(QSqlDatabase& db, qint64 after, qint64 upTo, bool) {
    struct Row {
        qint64 rowid;
        QByteArray packed;
    };
    QVector<Row> rows;
    {
        QSqlQuery read(db);
        read.prepare(QStringLiteral("SELECT rowid, raw FROM messages WHERE rowid > :after AND rowid <= :upTo "
                                    "AND typeof(raw) = 'text' AND length(raw) > 0 ORDER BY rowid;"));
        read.bindValue(QStringLiteral(":after"), after);
        read.bindValue(QStringLiteral(":upTo"), upTo);
        if (!read.exec()) return reportFailure(read);
        while (read.next()) {
            const QJsonObject raw = ZaloOfflineStore::decodeRaw(read.value(1));
            if (!raw.isEmpty()) rows.append({read.value(0).toLongLong(), ZaloOfflineStore::encodeRaw(raw)});
        }
        if (!finishRead(read)) return false;
    }
    QSqlQuery write(db);
    if (!write.prepare(QStringLiteral("UPDATE messages SET raw = :raw WHERE rowid = :rowid;"))) return reportFailure(write);
    for (const auto& row : rows) {
        write.bindValue(QStringLiteral(":raw"), row.packed);
        write.bindValue(QStringLiteral(":rowid"), row.rowid);
        if (!write.exec()) return reportFailure(write);
    }
    return true;
}

void enableIncrementalVacuum(QSqlDatabase& db) {
    int mode = 0;
    {
        QSqlQuery query(db);
        if (!query.exec(QStringLiteral("PRAGMA auto_vacuum;")) || !query.next()) {
            reportFailure(query);
            return;
        }
        mode = query.value(0).toInt();
    }
    if (mode == 2) return;
    if (!runStatement(db, "PRAGMA auto_vacuum = INCREMENTAL;") || !runStatement(db, "VACUUM;")) {
        qWarning() << "offline maintenance could not compact the store; it will retry on next start";
    }
}

const ChunkedStep kDedupStep{"dedup_cursor", "dedup_cli_version", "1", &dedupCliMessages};
const ChunkedStep kRawCodecStep{"raw_codec_cursor", "raw_codec", "z1", &reencodeRawChunk};
const ChunkedStep kMediaStep{"media_label_cursor", "media_label_cleanup", "1", &cleanMediaLabels};
const ChunkedStep kTtlStep{"ttl_cursor", "ttl_version", "2", &reparseExpiry};
const ChunkedStep kFtsStep{"fts_cursor", "fts_version", "2", &indexChunk};

bool prepareFtsStep(QSqlDatabase& db) {
    QString done;
    QString cursor;
    if (!readMeta(db, kFtsStep.doneKey, &done) || !readMeta(db, kFtsStep.cursorKey, &cursor)) return false;
    if (done == QLatin1String(kFtsStep.doneValue) || !cursor.isEmpty()) return true;
    if (!runStatement(db, "BEGIN IMMEDIATE;")) return false;
    const bool ok = runStatement(db, "DROP TABLE IF EXISTS messages_fts;")
                    && runStatement(db, ZaloOfflineStore::kSqlCreateMessagesFts);
    return finishTransaction(db, ok);
}

bool stopRequested(const BackfillOptions& options) {
    return options.stop && options.stop->load();
}

StepStatus runChunked(QSqlDatabase& db, const BackfillOptions& options, const ChunkedStep& step, int* chunksRun) {
    QString done;
    if (!readMeta(db, step.doneKey, &done)) return StepStatus::Failed;
    if (done == QLatin1String(step.doneValue)) return StepStatus::Done;
    for (;;) {
        if (stopRequested(options)) return StepStatus::Interrupted;
        if (options.maxChunks >= 0 && *chunksRun >= options.maxChunks) return StepStatus::Interrupted;
        QString cursorText;
        if (!readMeta(db, step.cursorKey, &cursorText)) return StepStatus::Failed;
        const bool fresh = cursorText.isEmpty();
        const qint64 after = cursorText.toLongLong();
        if (!runStatement(db, "BEGIN IMMEDIATE;")) return StepStatus::Failed;
        qint64 upTo = after;
        int rows = 0;
        bool ok = chunkBounds(db, after, options.chunkRows, &upTo, &rows) && step.work(db, after, upTo, fresh)
                  && writeMeta(db, step.cursorKey, QString::number(upTo));
        const bool last = rows < options.chunkRows;
        if (ok && last) ok = writeMeta(db, step.doneKey, QString::fromLatin1(step.doneValue));
        if (!finishTransaction(db, ok)) return StepStatus::Failed;
        ++*chunksRun;
        if (last) return StepStatus::Done;
    }
}

bool scrubRecalledRows(QSqlDatabase& db) {
    struct Scrub {
        qint64 rowid;
        QVariant raw;
    };
    QVector<Scrub> scrubs;
    {
        QSqlQuery read(db);
        if (!read.exec("SELECT rowid, raw FROM messages WHERE is_recalled = 1 "
                       "AND (length(coalesce(raw, '')) > 0 OR coalesce(href, '') <> '' OR coalesce(file_size, 0) <> 0);"))
            return reportFailure(read);
        while (read.next()) {
            const QByteArray scrubbed = ZaloOfflineStore::encodeRaw(
                ZaloOfflineStore::recalledRaw(ZaloOfflineStore::decodeRaw(read.value(1))));
            scrubs.append({read.value(0).toLongLong(),
                           scrubbed.isEmpty() ? QVariant(QString()) : QVariant(scrubbed)});
        }
        if (!finishRead(read)) return false;
    }
    QSqlQuery write(db);
    if (!write.prepare(QStringLiteral("UPDATE messages SET raw = :raw, href = '', file_size = 0 WHERE rowid = :rowid;")))
        return reportFailure(write);
    for (const auto& scrub : scrubs) {
        write.bindValue(QStringLiteral(":raw"), scrub.raw);
        write.bindValue(QStringLiteral(":rowid"), scrub.rowid);
        if (!write.exec()) return reportFailure(write);
    }
    return true;
}

bool scrubRecalledStep(QSqlDatabase& db) {
    if (!runStatement(db, "BEGIN IMMEDIATE;")) return false;
    const bool ok = scrubRecalledRows(db) && writeMeta(db, "recall_scrub_version", QStringLiteral("1"));
    if (!finishTransaction(db, ok)) return false;
    runStatement(db, "PRAGMA incremental_vacuum;");
    return true;
}

bool tsIndexStep(QSqlDatabase& db) {
    if (!runStatement(db, "BEGIN IMMEDIATE;")) return false;
    const bool ok = runStatement(db, "CREATE INDEX IF NOT EXISTS idx_messages_ts ON messages(ts);")
                    && writeMeta(db, "ts_index_version", QStringLiteral("1"));
    return finishTransaction(db, ok);
}

BackfillOutcome outcomeOf(StepStatus status) {
    return status == StepStatus::Failed ? BackfillOutcome::Failed : BackfillOutcome::Pending;
}

BackfillOutcome runSteps(QSqlDatabase& db, const BackfillOptions& options) {
    if (!runStatement(db, "PRAGMA busy_timeout=5000;") || !runStatement(db, "PRAGMA synchronous=NORMAL;"))
        return BackfillOutcome::Failed;
    int chunksRun = 0;
    const StepStatus dedup = runChunked(db, options, kDedupStep, &chunksRun);
    if (dedup != StepStatus::Done) return outcomeOf(dedup);
    const StepStatus codec = runChunked(db, options, kRawCodecStep, &chunksRun);
    if (codec != StepStatus::Done) return outcomeOf(codec);
    enableIncrementalVacuum(db);
    const StepStatus media = runChunked(db, options, kMediaStep, &chunksRun);
    if (media != StepStatus::Done) return outcomeOf(media);
    const StepStatus ttl = runChunked(db, options, kTtlStep, &chunksRun);
    if (ttl != StepStatus::Done) return outcomeOf(ttl);
    QString scrubbed;
    if (!readMeta(db, "recall_scrub_version", &scrubbed)) return BackfillOutcome::Failed;
    if (scrubbed != QLatin1String("1")) {
        if (stopRequested(options)) return BackfillOutcome::Pending;
        if (!scrubRecalledStep(db)) return BackfillOutcome::Failed;
    }
    QString tsIndexed;
    if (!readMeta(db, "ts_index_version", &tsIndexed)) return BackfillOutcome::Failed;
    if (tsIndexed != QLatin1String("1")) {
        if (stopRequested(options)) return BackfillOutcome::Pending;
        if (!tsIndexStep(db)) return BackfillOutcome::Failed;
    }
    if (!options.includeFts) return BackfillOutcome::Complete;
    if (stopRequested(options)) return BackfillOutcome::Pending;
    if (!prepareFtsStep(db)) return BackfillOutcome::Failed;
    const StepStatus fts = runChunked(db, options, kFtsStep, &chunksRun);
    if (fts != StepStatus::Done) return outcomeOf(fts);
    return BackfillOutcome::Complete;
}

}

BackfillOutcome runOfflineBackfill(const QString& dbPath, const BackfillOptions& options) {
    if (dbPath.isEmpty() || options.chunkRows <= 0 || !QFileInfo::exists(dbPath)) return BackfillOutcome::Failed;
    const QString connName = QStringLiteral("offline_backfill_%1").arg(QUuid::createUuid().toString(QUuid::Id128));
    BackfillOutcome outcome = BackfillOutcome::Failed;
    {
        QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connName);
        db.setDatabaseName(dbPath);
        if (db.open()) {
            outcome = runSteps(db, options);
        } else {
            qWarning() << "offline maintenance cannot open store";
        }
        db.close();
    }
    QSqlDatabase::removeDatabase(connName);
    return outcome;
}

OfflineBackfillThread::OfflineBackfillThread(QString dbPath, bool includeFts)
    : m_dbPath(std::move(dbPath)), m_includeFts(includeFts) {}

void OfflineBackfillThread::run() {
    BackfillOptions options;
    options.stop = &m_stop;
    options.includeFts = m_includeFts;
    m_outcome.store(runOfflineBackfill(m_dbPath, options));
}

}

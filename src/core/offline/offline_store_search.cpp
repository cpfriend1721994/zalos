#include "offline_store.h"

#include "offline_store_internal.h"
#include "search_query.h"
#include "../models/text_fold.h"

#include <QDateTime>

namespace Zalos::Core::Offline {

using namespace StoreInternal;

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

}

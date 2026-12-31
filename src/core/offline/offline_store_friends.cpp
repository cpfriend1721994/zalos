#include "offline_store.h"

#include "offline_store_internal.h"

#include <QJsonDocument>
#include <QJsonObject>

namespace Zalos::Core::Offline {

using namespace StoreInternal;

namespace {

constexpr QLatin1String kBirthdaysKey("friend_birthdays");

}

void ZaloOfflineStore::createFriendBook() {
    Db::Query q(m_db);
    q.exec(QStringLiteral("CREATE TABLE IF NOT EXISTS friend_book (owner TEXT NOT NULL, uid TEXT NOT NULL, "
           "is_close INTEGER NOT NULL DEFAULT 0, quiet_ts INTEGER NOT NULL DEFAULT 0, PRIMARY KEY (owner, uid));"));
}

QHash<QString, FriendRecord> ZaloOfflineStore::loadFriendBook(const QString& owner) const {
    QHash<QString, FriendRecord> records;
    if (!m_db.isOpen() || owner.isEmpty()) return records;
    Db::Query q(m_db);
    q.prepare(QStringLiteral("SELECT uid, is_close, quiet_ts, note, remind_days, remind_from, remind_shown FROM friend_book WHERE owner = ?1;"));
    q.bindText(1, owner);
    if (!q.exec()) return records;
    while (q.next()) {
        records.insert(q.textAt(0), {.close = q.int64At(1) != 0, .quietTs = q.int64At(2), .note = q.textAt(3),
                                     .remindDays = int(q.int64At(4)), .remindFrom = q.int64At(5), .remindShown = q.int64At(6)});
    }
    return records;
}

bool ZaloOfflineStore::saveFriendRecord(const QString& owner, const QString& uid, const FriendRecord& record) {
    if (!m_db.isOpen() || owner.isEmpty() || uid.isEmpty()) return false;
    Db::Query q(m_db);
    if (record == FriendRecord{}) {
        q.prepare(QStringLiteral("DELETE FROM friend_book WHERE owner = ?1 AND uid = ?2;"));
    } else {
        q.prepare(QStringLiteral("INSERT OR REPLACE INTO friend_book (owner, uid, is_close, quiet_ts, note, remind_days, "
                                 "remind_from, remind_shown) VALUES (?1, ?2, ?3, ?4, COALESCE(?5, ''), ?6, ?7, ?8);"));
        q.bindInt64(3, record.close ? 1 : 0);
        q.bindInt64(4, record.quietTs);
        q.bindText(5, record.note);
        q.bindInt64(6, record.remindDays);
        q.bindInt64(7, record.remindFrom);
        q.bindInt64(8, record.remindShown);
    }
    q.bindText(1, owner);
    q.bindText(2, uid);
    return q.exec();
}

QHash<QString, QString> ZaloOfflineStore::loadBirthdays() const {
    QHash<QString, QString> days;
    const QJsonObject stored = QJsonDocument::fromJson(metaValue(kBirthdaysKey).toUtf8()).object();
    days.reserve(stored.size());
    for (auto it = stored.begin(); it != stored.end(); ++it) days.insert(it.key(), it.value().toString());
    return days;
}

void ZaloOfflineStore::saveBirthdays(const QHash<QString, QString>& days) {
    QJsonObject stored;
    for (auto it = days.cbegin(); it != days.cend(); ++it) stored.insert(it.key(), it.value());
    setMetaValue(kBirthdaysKey, QString::fromUtf8(QJsonDocument(stored).toJson(QJsonDocument::Compact)));
}

QHash<QString, ChatActivity> ZaloOfflineStore::chatActivityAt(const QString& dbPath) {
    QHash<QString, ChatActivity> activity;
    WorkerConnection source(dbPath, false);
    if (!source.db().isOpen()) return activity;
    Db::Query q(source.db());
    if (!q.exec(QStringLiteral("SELECT conv_id, COUNT(*), MIN(ts), MAX(ts) FROM messages WHERE ts > 0 GROUP BY conv_id;")))
        return activity;
    while (q.next()) activity.insert(q.textAt(0), {int(q.int64At(1)), q.int64At(2), q.int64At(3)});
    return activity;
}

}

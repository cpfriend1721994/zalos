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
           "quiet_ts INTEGER NOT NULL DEFAULT 0, PRIMARY KEY (owner, uid));"));
}

QHash<QString, qint64> ZaloOfflineStore::loadHiddenFromQuiet(const QString& owner) const {
    QHash<QString, qint64> hidden;
    if (!m_db.isOpen() || owner.isEmpty()) return hidden;
    Db::Query q(m_db);
    q.prepare(QStringLiteral("SELECT uid, quiet_ts FROM friend_book WHERE owner = ?1 AND quiet_ts > 0;"));
    q.bindText(1, owner);
    if (!q.exec()) return hidden;
    while (q.next()) hidden.insert(q.textAt(0), q.int64At(1));
    return hidden;
}

bool ZaloOfflineStore::saveHiddenFromQuiet(const QString& owner, const QString& uid, qint64 ts) {
    if (!m_db.isOpen() || owner.isEmpty() || uid.isEmpty()) return false;
    Db::Query q(m_db);
    q.prepare(QStringLiteral("INSERT OR REPLACE INTO friend_book (owner, uid, quiet_ts) VALUES (?1, ?2, ?3);"));
    q.bindText(1, owner);
    q.bindText(2, uid);
    q.bindInt64(3, ts);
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

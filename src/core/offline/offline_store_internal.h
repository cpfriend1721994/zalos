#pragma once

#include "offline_store.h"

#include <QFileInfo>
#include <QSet>
#include <QVariant>

namespace Zalos::Core::Offline::StoreInternal {

inline void bindNullableText(Db::Query& q, int index, const QString& value) {
    q.bindText(index, value);
}

inline void bindNullableBlob(Db::Query& q, int index, const QByteArray& value) {
    q.bindBlob(index, value);
}

inline void bindVariantAt(Db::Query& q, int position, const QVariant& value) {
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

class WorkerConnection {
public:
    WorkerConnection(const QString& dbPath, bool writable) {
        if (dbPath.isEmpty() || !QFileInfo::exists(dbPath)) return;
        m_db = Db::Database::open(dbPath, writable ? Db::OpenMode::ReadWriteCreate : Db::OpenMode::ReadOnly);
        if (m_db.isOpen()) m_db.applyOptions({});
    }
    WorkerConnection(const WorkerConnection&) = delete;
    WorkerConnection& operator=(const WorkerConnection&) = delete;

    Db::Database& db() { return m_db; }

private:
    Db::Database m_db;
};

constexpr int kInChunkValues = 500;

template <typename OnRow>
bool selectInChunks(const Db::Database& db, const QString& prefixSql, const QString& suffixSql, const QStringList& values,
                    OnRow onRow, const QString& fixedBind = QString()) {
    for (int start = 0; start < values.size(); start += kInChunkValues) {
        const int end = qMin(start + kInChunkValues, static_cast<int>(values.size()));
        const int count = end - start;
        QStringList marks;
        marks.reserve(count);
        for (int i = 0; i < count; ++i) marks.append(QStringLiteral("?"));
        Db::Query q(db);
        if (!q.prepare(prefixSql + marks.join(QLatin1Char(',')) + suffixSql)) return false;
        if (!fixedBind.isEmpty()) q.addBindValue(fixedBind);
        for (int i = start; i < end; ++i) q.addBindValue(values.at(i));
        if (!q.exec()) return false;
        while (q.next()) onRow(q);
    }
    return true;
}

inline bool execInChunks(const Db::Database& db, const QString& prefixSql, const QString& suffixSql,
                         const QStringList& values, const QString& fixedBind = QString()) {
    return selectInChunks(db, prefixSql, suffixSql, values, [](const Db::Query&) {}, fixedBind);
}

inline QStringList mergeSeenUids(const QStringList& existing, const QStringList& incoming) {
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

qint64 messageTsOn(const Db::Database& db, const QString& msgId, QString* convId);
int countMessagesBetweenOn(const Db::Database& db, const QString& convId, qint64 fromTs, qint64 toTs);
int countIncomingAfterOn(const Db::Database& db, const QString& convId, qulonglong readPoint);
QVector<Models::MessageItem> loadMessagesOn(const Db::Database& db, const QString& convId, QHash<QString, QJsonObject>* raws,
                                            int limit, qint64 beforeTs, bool* ok = nullptr);
void pruneTombstones(const Db::Database& db);

}

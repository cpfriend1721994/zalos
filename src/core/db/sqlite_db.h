#pragma once

#include <QByteArray>
#include <QByteArrayView>
#include <QString>
#include <QStringView>
#include <QVariant>

#include <atomic>
#include <memory>

struct sqlite3;
struct sqlite3_stmt;

namespace Zalos::Core::Db {

enum class OpenMode { ReadOnly, ReadWrite, ReadWriteCreate };
enum class Persistence { Transient, Persistent };

struct OpenOptions {
    int cacheSizeKiB{1024};
    qint64 mmapSize{0};
    bool tempStoreMemory{true};
    int busyTimeoutMs{5000};
};

class Database {
public:
    Database();
    ~Database();
    Database(Database&& other) noexcept;
    Database& operator=(Database&& other) noexcept;
    Database(const Database&) = delete;
    Database& operator=(const Database&) = delete;

    static Database open(const QString& path, OpenMode mode, int busyTimeoutMs = 5000);
    bool applyOptions(const OpenOptions& options);

    bool isOpen() const;
    bool exec(QStringView sql);
    bool transaction();
    bool commit();
    bool rollback();
    qint64 lastInsertRowId() const;
    int changes() const;
    void releaseMemory();
    static qint64 memoryInUse();
    void pollWhenBusy(int timeoutMs);
    void giveUpWhen(const std::atomic<bool>* stop);
    static void waitForWriteTurn(int maxMs);
    QString pragma(QStringView name) const;
    QString lastErrorText() const;
    int lastErrorCode() const;
    QString path() const;
    void close();
    void adoptCurrentThread();

    sqlite3* handle() const;

private:
    struct Shared;
    std::shared_ptr<Shared> m_shared;
    friend class Query;
};

class Query {
public:
    explicit Query(const Database& db);
    ~Query();
    Query(Query&& other) noexcept;
    Query& operator=(Query&& other) noexcept;
    Query(const Query&) = delete;
    Query& operator=(const Query&) = delete;

    bool prepare(QStringView sql, Persistence persistence = Persistence::Transient);
    void bindValue(QStringView name, const QVariant& value);
    void addBindValue(const QVariant& value);
    void bindInt64(int index, qint64 value);
    void bindDouble(int index, double value);
    void bindText(int index, QStringView value);
    void bindBlob(int index, QByteArrayView value);
    void bindNull(int index);

    bool exec();
    bool exec(QStringView sql);
    bool next();

    QVariant value(int column) const;
    qint64 int64At(int column) const;
    double doubleAt(int column) const;
    QString textAt(int column) const;
    QByteArray blobAt(int column) const;
    bool isNullAt(int column) const;

    int columnCount() const;
    QString columnName(int column) const;
    int numRowsAffected() const;
    QVariant lastInsertId() const;
    void finish();
    bool isActive() const;
    bool isPrepared() const;
    QString lastErrorText() const;

private:
    std::shared_ptr<Database::Shared> m_db;
    sqlite3_stmt* m_stmt{nullptr};
    int m_bindCursor{0};
    bool m_active{false};
    bool m_hasRow{false};
    bool m_needsReset{false};
    Persistence m_persistence{Persistence::Transient};
    QString m_lastError;
    friend class Transaction;
};

class Transaction {
public:
    explicit Transaction(Database& db);
    ~Transaction();
    Transaction(const Transaction&) = delete;
    Transaction& operator=(const Transaction&) = delete;

    bool ok() const;
    bool commit();

private:
    Database& m_db;
    bool m_open{false};
};

inline Query& cached(std::unique_ptr<Query>& slot, const Database& db, QStringView sql)
{
    if (!slot || !slot->isPrepared()) {
        slot = std::make_unique<Query>(db);
        slot->prepare(sql, Persistence::Persistent);
    }
    return *slot;
}

template <typename Value, typename Read>
Value firstRowOr(Query& query, Value fallback, Read read)
{
    if (query.exec() && query.next()) fallback = read(query);
    query.finish();
    return fallback;
}

QString sqliteVersion();
bool hasFts5();

}

#include "core/db/sqlite_db.h"

#include <sqlite3.h>

#include <QDebug>
#include <QMetaType>
#include <QMutex>
#include <QThread>
#include <QWaitCondition>

#include <utility>

namespace Zalos::Core::Db {

struct Database::Shared {
    sqlite3* handle{nullptr};
    QString path;
    QThread* owner{nullptr};

    ~Shared()
    {
        if (handle) sqlite3_close_v2(handle);
    }
};

namespace {

struct WriteTurn {
    QMutex mutex;
    QWaitCondition released;
};

WriteTurn& writeTurn()
{
    static WriteTurn turn;
    return turn;
}

constexpr char kMultiStatementError[] = "Unable to execute multiple statements at a time";

inline bool ownedByCurrentThread(const QThread* owner)
{
    return !owner || owner == QThread::currentThread();
}

QString sqliteErrorText(sqlite3* db)
{
    return db ? QString::fromUtf8(sqlite3_errmsg(db)) : QString();
}

QString trailingSqlError(sqlite3* db, const char* tail, const char* end)
{
    if (!tail) return {};
    while (tail < end) {
        while (tail < end) {
            const unsigned char ch = static_cast<unsigned char>(*tail);
            if (ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n' || ch == '\f' || ch == '\v' || ch == ';') {
                ++tail;
            } else {
                break;
            }
        }
        if (tail >= end) break;
        sqlite3_stmt* extra = nullptr;
        const char* next = nullptr;
        const int rc = sqlite3_prepare_v3(db, tail, static_cast<int>(end - tail), 0, &extra, &next);
        if (rc != SQLITE_OK) return sqliteErrorText(db);
        const bool hasStatement = extra != nullptr;
        sqlite3_finalize(extra);
        if (hasStatement) return QString::fromLatin1(kMultiStatementError);
        if (!next || next <= tail) break;
        tail = next;
    }
    return {};
}

void releaseStatement(sqlite3_stmt*& stmt)
{
    if (!stmt) return;
    sqlite3_finalize(stmt);
    stmt = nullptr;
}

QString columnText(sqlite3_stmt* stmt, int column)
{
    const auto* text = static_cast<const QChar*>(sqlite3_column_text16(stmt, column));
    if (!text) return {};
    return QString(text, sqlite3_column_bytes16(stmt, column) / static_cast<int>(sizeof(QChar)));
}

QByteArrayView columnBlobView(sqlite3_stmt* stmt, int column)
{
    const auto* data = static_cast<const char*>(sqlite3_column_blob(stmt, column));
    if (!data) return {};
    return QByteArrayView(data, sqlite3_column_bytes(stmt, column));
}

QVariant columnVariant(sqlite3_stmt* stmt, int column)
{
    switch (sqlite3_column_type(stmt, column)) {
    case SQLITE_INTEGER:
        return QVariant(static_cast<qlonglong>(sqlite3_column_int64(stmt, column)));
    case SQLITE_FLOAT:
        return QVariant(sqlite3_column_double(stmt, column));
    case SQLITE_TEXT:
        return QVariant(columnText(stmt, column));
    case SQLITE_BLOB: {
        const QByteArrayView view = columnBlobView(stmt, column);
        return QVariant(view.isEmpty() ? QByteArray() : QByteArray(view.data(), view.size()));
    }
    default:
        return QVariant(QMetaType::fromType<QString>());
    }
}

int bindTextAt(sqlite3_stmt* stmt, int index, QStringView value)
{
    if (value.isNull()) return sqlite3_bind_null(stmt, index);
    const QByteArray utf8 = value.toUtf8();
    return sqlite3_bind_text(stmt, index, utf8.constData(), static_cast<int>(utf8.size()), SQLITE_TRANSIENT);
}

int bindBlobAt(sqlite3_stmt* stmt, int index, QByteArrayView value)
{
    if (value.isNull()) return sqlite3_bind_null(stmt, index);
    if (value.isEmpty()) return sqlite3_bind_zeroblob(stmt, index, 0);
    return sqlite3_bind_blob(stmt, index, value.data(), static_cast<int>(value.size()), SQLITE_TRANSIENT);
}

int bindVariantAt(sqlite3_stmt* stmt, int index, const QVariant& value)
{
    if (!value.isValid() || value.isNull()) return sqlite3_bind_null(stmt, index);
    switch (value.typeId()) {
    case QMetaType::Bool:
        return sqlite3_bind_int64(stmt, index, value.toBool() ? 1 : 0);
    case QMetaType::Int:
    case QMetaType::UInt:
    case QMetaType::LongLong:
    case QMetaType::ULongLong:
        return sqlite3_bind_int64(stmt, index, value.toLongLong());
    case QMetaType::Double:
    case QMetaType::Float:
        return sqlite3_bind_double(stmt, index, value.toDouble());
    case QMetaType::QByteArray: {
        const QByteArray bytes = value.toByteArray();
        return bindBlobAt(stmt, index, bytes);
    }
    default:
        return bindTextAt(stmt, index, value.toString());
    }
}

void rewindForBind(sqlite3_stmt* stmt, bool& active, bool& hasRow, bool& needsReset)
{
    if (!active && !hasRow && !needsReset) return;
    sqlite3_reset(stmt);
    active = false;
    hasRow = false;
    needsReset = false;
}

int namedParameterIndex(sqlite3_stmt* stmt, const QByteArray& name)
{
    if (const int index = sqlite3_bind_parameter_index(stmt, name.constData()); index != 0) return index;
    if (name.startsWith(':') || name.startsWith('@') || name.startsWith('$')) return 0;
    for (const char prefix : {':', '@', '$'}) {
        const QByteArray prefixed = QByteArray(1, prefix) + name;
        if (const int index = sqlite3_bind_parameter_index(stmt, prefixed.constData()); index != 0) return index;
    }
    return 0;
}

}

Database::Database() = default;

Database::~Database() = default;

Database::Database(Database&& other) noexcept
    : m_shared(std::move(other.m_shared))
{
}

Database& Database::operator=(Database&& other) noexcept
{
    m_shared = std::move(other.m_shared);
    return *this;
}

Database Database::open(const QString& path, OpenMode mode, int busyTimeoutMs)
{
    int flags = SQLITE_OPEN_NOMUTEX;
    switch (mode) {
    case OpenMode::ReadOnly:
        flags |= SQLITE_OPEN_READONLY;
        break;
    case OpenMode::ReadWrite:
        flags |= SQLITE_OPEN_READWRITE;
        break;
    case OpenMode::ReadWriteCreate:
        flags |= SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE;
        break;
    }

    const QByteArray file = path.toUtf8();
    sqlite3* handle = nullptr;
    const int rc = sqlite3_open_v2(file.constData(), &handle, flags, nullptr);
    if (rc != SQLITE_OK) {
        qWarning() << "sqlite open failed:" << sqliteErrorText(handle);
        sqlite3_close_v2(handle);
        return {};
    }
    sqlite3_extended_result_codes(handle, 1);
    sqlite3_busy_timeout(handle, busyTimeoutMs);

    Database result;
    result.m_shared = std::make_shared<Shared>();
    result.m_shared->handle = handle;
    result.m_shared->path = path;
    result.m_shared->owner = QThread::currentThread();
    return result;
}

bool Database::applyOptions(const OpenOptions& options)
{
    if (!isOpen()) return false;
    if (options.busyTimeoutMs >= 0) sqlite3_busy_timeout(m_shared->handle, options.busyTimeoutMs);
    bool ok = true;
    if (options.cacheSizeKiB != 0) {
        const int cacheValue = options.cacheSizeKiB > 0 ? -options.cacheSizeKiB : options.cacheSizeKiB;
        ok = exec(QStringLiteral("PRAGMA cache_size=%1;").arg(cacheValue)) && ok;
    }
    if (options.mmapSize >= 0) ok = exec(QStringLiteral("PRAGMA mmap_size=%1;").arg(options.mmapSize)) && ok;
    if (options.tempStoreMemory) ok = exec(QStringLiteral("PRAGMA temp_store=MEMORY;")) && ok;
    return ok;
}

void Database::pollWhenBusy(int timeoutMs)
{
    if (!isOpen()) return;
    sqlite3_busy_handler(
        m_shared->handle,
        [](void* limit, int waitedMs) -> int {
            if (waitedMs >= static_cast<int>(reinterpret_cast<qintptr>(limit))) return 0;
            waitForWriteTurn(1);
            return 1;
        },
        reinterpret_cast<void*>(static_cast<qintptr>(timeoutMs)));
}

void Database::giveUpWhen(const std::atomic<bool>* stop)
{
    if (!isOpen() || !stop) return;
    void* flag = const_cast<std::atomic<bool>*>(stop);
    sqlite3_progress_handler(
        m_shared->handle, 20000,
        [](void* wanted) -> int { return static_cast<const std::atomic<bool>*>(wanted)->load() ? 1 : 0; }, flag);
    sqlite3_busy_handler(
        m_shared->handle,
        [](void* wanted, int tries) -> int {
            if (static_cast<const std::atomic<bool>*>(wanted)->load() || tries >= 1000) return 0;
            waitForWriteTurn(5);
            return 1;
        },
        flag);
}

void Database::waitForWriteTurn(int maxMs)
{
    WriteTurn& turn = writeTurn();
    const QMutexLocker lock(&turn.mutex);
    turn.released.wait(&turn.mutex, static_cast<unsigned long>(qMax(1, maxMs)));
}

bool Database::isOpen() const
{
    return m_shared && m_shared->handle;
}

bool Database::exec(QStringView sql)
{
    Query query(*this);
    return query.exec(sql);
}

bool Database::transaction()
{
    return exec(u"BEGIN");
}

bool Database::commit()
{
    const bool done = exec(u"COMMIT");
    if (done) writeTurn().released.wakeAll();
    return done;
}

bool Database::rollback()
{
    const bool done = exec(u"ROLLBACK");
    writeTurn().released.wakeAll();
    return done;
}

qint64 Database::lastInsertRowId() const
{
    return isOpen() ? sqlite3_last_insert_rowid(m_shared->handle) : 0;
}

int Database::changes() const
{
    return isOpen() ? sqlite3_changes(m_shared->handle) : 0;
}

void Database::releaseMemory()
{
    Q_ASSERT(!m_shared || ownedByCurrentThread(m_shared->owner));
    if (isOpen()) sqlite3_db_release_memory(m_shared->handle);
}

qint64 Database::memoryInUse()
{
    return sqlite3_memory_used();
}

QString Database::pragma(QStringView name) const
{
    Query query(*this);
    if (!query.prepare(QStringLiteral("PRAGMA ") + name.toString())) return {};
    if (!query.exec() || !query.next()) return {};
    return query.textAt(0);
}

QString Database::lastErrorText() const
{
    return m_shared ? sqliteErrorText(m_shared->handle) : QString();
}

int Database::lastErrorCode() const
{
    return (m_shared && m_shared->handle) ? sqlite3_extended_errcode(m_shared->handle) : 0;
}

QString Database::path() const
{
    return m_shared ? m_shared->path : QString();
}

void Database::close()
{
    Q_ASSERT(!m_shared || ownedByCurrentThread(m_shared->owner));
    if (!isOpen()) return;
    sqlite3_close_v2(m_shared->handle);
    m_shared->handle = nullptr;
}

void Database::adoptCurrentThread()
{
    if (m_shared) m_shared->owner = QThread::currentThread();
}

sqlite3* Database::handle() const
{
    return m_shared ? m_shared->handle : nullptr;
}

Query::Query(const Database& db)
    : m_db(db.m_shared)
{
}

Query::~Query()
{
    releaseStatement(m_stmt);
}

Query::Query(Query&& other) noexcept
    : m_db(std::move(other.m_db))
    , m_stmt(std::exchange(other.m_stmt, nullptr))
    , m_bindCursor(std::exchange(other.m_bindCursor, 0))
    , m_active(std::exchange(other.m_active, false))
    , m_hasRow(std::exchange(other.m_hasRow, false))
    , m_needsReset(std::exchange(other.m_needsReset, false))
    , m_persistence(other.m_persistence)
    , m_lastError(std::move(other.m_lastError))
{
}

Query& Query::operator=(Query&& other) noexcept
{
    if (this != &other) {
        releaseStatement(m_stmt);
        m_db = std::move(other.m_db);
        m_stmt = std::exchange(other.m_stmt, nullptr);
        m_bindCursor = std::exchange(other.m_bindCursor, 0);
        m_active = std::exchange(other.m_active, false);
        m_hasRow = std::exchange(other.m_hasRow, false);
        m_needsReset = std::exchange(other.m_needsReset, false);
        m_persistence = other.m_persistence;
        m_lastError = std::move(other.m_lastError);
    }
    return *this;
}

bool Query::prepare(QStringView sql, Persistence persistence)
{
    Q_ASSERT(!m_db || ownedByCurrentThread(m_db->owner));
    releaseStatement(m_stmt);
    m_bindCursor = 0;
    m_active = false;
    m_hasRow = false;
    m_needsReset = false;
    m_persistence = persistence;
    m_lastError.clear();

    sqlite3* handle = m_db ? m_db->handle : nullptr;
    if (!handle) {
        m_lastError = QStringLiteral("Database is not open");
        return false;
    }

    const QByteArray text = sql.toUtf8();
    const char* const end = text.constData() + text.size();
    const char* tail = nullptr;
    const unsigned int flags = persistence == Persistence::Persistent ? SQLITE_PREPARE_PERSISTENT : 0;
    const int rc = sqlite3_prepare_v3(handle, text.constData(), static_cast<int>(text.size()), flags, &m_stmt, &tail);
    if (rc != SQLITE_OK) {
        m_stmt = nullptr;
        m_lastError = sqliteErrorText(handle);
        qWarning() << "sqlite prepare failed:" << m_lastError;
        return false;
    }
    if (!m_stmt) {
        m_lastError = QStringLiteral("Empty SQL statement");
        return false;
    }

    m_lastError = trailingSqlError(handle, tail, end);
    if (!m_lastError.isEmpty()) {
        releaseStatement(m_stmt);
        qWarning() << "sqlite prepare failed:" << m_lastError;
        return false;
    }
    return true;
}

void Query::bindValue(QStringView name, const QVariant& value)
{
    Q_ASSERT(!m_db || ownedByCurrentThread(m_db->owner));
    if (!m_stmt) return;
    rewindForBind(m_stmt, m_active, m_hasRow, m_needsReset);
    const QByteArray key = name.toUtf8();
    const int index = namedParameterIndex(m_stmt, key);
    if (index == 0) {
        m_lastError = QStringLiteral("No such named parameter");
        return;
    }
    if (bindVariantAt(m_stmt, index, value) != SQLITE_OK) m_lastError = sqliteErrorText(sqlite3_db_handle(m_stmt));
}

void Query::addBindValue(const QVariant& value)
{
    Q_ASSERT(!m_db || ownedByCurrentThread(m_db->owner));
    if (!m_stmt || !m_db) return;
    rewindForBind(m_stmt, m_active, m_hasRow, m_needsReset);
    const int index = ++m_bindCursor;
    if (bindVariantAt(m_stmt, index, value) != SQLITE_OK) m_lastError = sqliteErrorText(sqlite3_db_handle(m_stmt));
}

void Query::bindInt64(int index, qint64 value)
{
    if (!m_stmt) return;
    rewindForBind(m_stmt, m_active, m_hasRow, m_needsReset);
    if (sqlite3_bind_int64(m_stmt, index, value) != SQLITE_OK) m_lastError = sqliteErrorText(sqlite3_db_handle(m_stmt));
}

void Query::bindDouble(int index, double value)
{
    if (!m_stmt) return;
    rewindForBind(m_stmt, m_active, m_hasRow, m_needsReset);
    if (sqlite3_bind_double(m_stmt, index, value) != SQLITE_OK) m_lastError = sqliteErrorText(sqlite3_db_handle(m_stmt));
}

void Query::bindText(int index, QStringView value)
{
    if (!m_stmt) return;
    rewindForBind(m_stmt, m_active, m_hasRow, m_needsReset);
    if (bindTextAt(m_stmt, index, value) != SQLITE_OK) m_lastError = sqliteErrorText(sqlite3_db_handle(m_stmt));
}

void Query::bindBlob(int index, QByteArrayView value)
{
    if (!m_stmt) return;
    rewindForBind(m_stmt, m_active, m_hasRow, m_needsReset);
    if (bindBlobAt(m_stmt, index, value) != SQLITE_OK) m_lastError = sqliteErrorText(sqlite3_db_handle(m_stmt));
}

void Query::bindNull(int index)
{
    if (!m_stmt) return;
    rewindForBind(m_stmt, m_active, m_hasRow, m_needsReset);
    if (sqlite3_bind_null(m_stmt, index) != SQLITE_OK) m_lastError = sqliteErrorText(sqlite3_db_handle(m_stmt));
}

bool Query::exec()
{
    Q_ASSERT(!m_db || ownedByCurrentThread(m_db->owner));
    if (!m_stmt) {
        m_lastError = QStringLiteral("No prepared statement");
        return false;
    }
    m_active = false;
    m_hasRow = false;
    m_needsReset = false;
    m_bindCursor = 0;
    sqlite3_reset(m_stmt);

    const int rc = sqlite3_step(m_stmt);
    m_needsReset = true;
    if (rc == SQLITE_ROW) {
        m_active = true;
        m_lastError.clear();
        return true;
    }
    if (rc == SQLITE_DONE) {
        m_lastError.clear();
        return true;
    }
    m_lastError = sqliteErrorText(sqlite3_db_handle(m_stmt));
    qWarning() << "sqlite exec failed:" << m_lastError;
    return false;
}

bool Query::exec(QStringView sql)
{
    if (!prepare(sql)) return false;
    return exec();
}

bool Query::next()
{
    Q_ASSERT(!m_db || ownedByCurrentThread(m_db->owner));
    if (!m_stmt || !m_active) return false;
    if (!m_hasRow) {
        m_hasRow = true;
        return true;
    }
    const int rc = sqlite3_step(m_stmt);
    if (rc == SQLITE_ROW) return true;
    m_active = false;
    m_hasRow = false;
    if (rc != SQLITE_DONE) {
        m_lastError = sqliteErrorText(sqlite3_db_handle(m_stmt));
        qWarning() << "sqlite step failed:" << m_lastError;
    }
    return false;
}

QVariant Query::value(int column) const
{
    if (!m_stmt || !m_hasRow) return {};
    return columnVariant(m_stmt, column);
}

qint64 Query::int64At(int column) const
{
    return (m_stmt && m_hasRow) ? sqlite3_column_int64(m_stmt, column) : 0;
}

double Query::doubleAt(int column) const
{
    return (m_stmt && m_hasRow) ? sqlite3_column_double(m_stmt, column) : 0.0;
}

QString Query::textAt(int column) const
{
    return (m_stmt && m_hasRow) ? columnText(m_stmt, column) : QString();
}

QByteArray Query::blobAt(int column) const
{
    if (!m_stmt || !m_hasRow) return {};
    const QByteArrayView view = columnBlobView(m_stmt, column);
    return view.isEmpty() ? QByteArray() : QByteArray(view.data(), view.size());
}

bool Query::isNullAt(int column) const
{
    return !(m_stmt && m_hasRow) || sqlite3_column_type(m_stmt, column) == SQLITE_NULL;
}

int Query::columnCount() const
{
    return m_stmt ? sqlite3_column_count(m_stmt) : 0;
}

QString Query::columnName(int column) const
{
    if (!m_stmt || column < 0 || column >= sqlite3_column_count(m_stmt)) return {};
    return QString::fromUtf8(sqlite3_column_name(m_stmt, column));
}

int Query::numRowsAffected() const
{
    return (m_db && m_db->handle) ? sqlite3_changes(m_db->handle) : 0;
}

QVariant Query::lastInsertId() const
{
    const sqlite3_int64 id = (m_db && m_db->handle) ? sqlite3_last_insert_rowid(m_db->handle) : 0;
    return id != 0 ? QVariant(static_cast<qlonglong>(id)) : QVariant();
}

void Query::finish()
{
    if (!m_stmt) return;
    sqlite3_reset(m_stmt);
    sqlite3_clear_bindings(m_stmt);
    m_bindCursor = 0;
    m_active = false;
    m_hasRow = false;
    m_needsReset = false;
}

bool Query::isActive() const
{
    return m_active;
}

bool Query::isPrepared() const
{
    return m_stmt != nullptr;
}

QString Query::lastErrorText() const
{
    return m_lastError;
}

Transaction::Transaction(Database& db)
    : m_db(db)
    , m_open(db.transaction())
{
}

Transaction::~Transaction()
{
    if (m_open) m_db.rollback();
}

bool Transaction::ok() const
{
    return m_open;
}

bool Transaction::commit()
{
    if (!m_open) return false;
    m_open = false;
    if (m_db.commit()) return true;
    m_db.rollback();
    return false;
}

QString sqliteVersion()
{
    return QString::fromUtf8(sqlite3_libversion());
}

bool hasFts5()
{
    Database probe = Database::open(QStringLiteral(":memory:"), OpenMode::ReadWriteCreate);
    return probe.exec(u"CREATE VIRTUAL TABLE zalos_fts5_probe USING fts5(body)");
}

}

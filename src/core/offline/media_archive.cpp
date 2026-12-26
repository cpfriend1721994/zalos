#include "base/background_job.h"
#include "network/curl_runtime.h"
#include "network/safe_network_access_manager.h"
#include "base/timeouts.h"
#include "media_archive.h"
#include "core/fs/file_utils.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QMutexLocker>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPointer>
#include "base/app_settings.h"
#include <QSslError>
#include <QStandardPaths>
#include <QThread>
#include <QThreadPool>

#include <algorithm>
#include <memory>

namespace Db = Zalos::Core::Db;

namespace Zalos::Core::Offline {

namespace {

constexpr qint64 kMb = 1024LL * 1024LL;
constexpr int kMaxRedirects = 3;
constexpr int kIndexBusyMs = 5000;
constexpr int kQueueVersionCurlRetry = 1;

bool hostMatchesDomain(const QString& host, const QString& domain) {
    return host == domain || host.endsWith(QLatin1Char('.') + domain);
}

QString suffixFromUrlOrName(const QString& url, const QString& fileName, const QString& kind) {
    QString ext = QFileInfo(fileName).suffix().toLower();
    if (ext.isEmpty()) ext = QFileInfo(QUrl(url).path()).suffix().toLower();
    QString clean;
    for (const QChar ch : std::as_const(ext)) {
        if (ch.isLetterOrNumber()) clean.append(ch);
    }
    if (clean.size() > 8) clean.clear();
    if (!clean.isEmpty()) return QLatin1Char('.') + clean;
    if (kind == QLatin1String("videos")) return QStringLiteral(".mp4");
    if (kind == QLatin1String("voice")) return QStringLiteral(".aac");
    if (kind == QLatin1String("photos")) return QStringLiteral(".jpg");
    return QString();
}

QString nonNull(const QString& s) {
    return s.isNull() ? QStringLiteral("") : s;
}

}

MediaArchive::MediaArchive(QObject* parent) : QObject(parent) {
    m_autoSavePhotos = Zalos::Core::AppSettings::readBool(QStringLiteral("mediaArchive/autoSavePhotos"), true);
    m_autoSaveVoice = Zalos::Core::AppSettings::readBool(QStringLiteral("mediaArchive/autoSaveVoice"), true);
    m_autoSaveVideos = Zalos::Core::AppSettings::readBool(QStringLiteral("mediaArchive/autoSaveVideos"), true);
    m_autoSaveFiles = Zalos::Core::AppSettings::readBool(QStringLiteral("mediaArchive/autoSaveFiles"), true);
    m_maxAutoSaveMb = qBound(0, Zalos::Core::AppSettings::readInt(QStringLiteral("mediaArchive/maxAutoSaveMb"), 25), 500);

    m_nam = new Zalos::Core::Network::SafeNetworkAccessManager(this);
    m_nam->setTransferTimeout(Zalos::Core::Timeouts::kMediaTransferMs);

    m_pumpTimer = new QTimer(this);
    m_pumpTimer->setSingleShot(true);
    connect(m_pumpTimer, &QTimer::timeout, this, &MediaArchive::pumpQueue);
    m_statsTimer = new QTimer(this);
    m_statsTimer->setSingleShot(true);
    m_statsTimer->setInterval(3000);
    connect(m_statsTimer, &QTimer::timeout, this, &MediaArchive::refreshStatsAsync);
}

MediaArchive::MediaArchive(WorkerTag, const QString& accountDir) : m_accountDir(accountDir) {
    const QString path = indexDatabasePath();
    if (path.isEmpty() || !QFileInfo::exists(path)) return;
    m_db = Db::Database::open(path, Db::OpenMode::ReadWrite);
    if (!m_db.isOpen()) return;
    Db::Query q(m_db);
    q.exec(QStringLiteral("PRAGMA synchronous=NORMAL;"));
    q.exec(QStringLiteral("PRAGMA temp_store=MEMORY;"));
    q.exec(QStringLiteral("PRAGMA cache_size=-1024;"));
    q.exec(QStringLiteral("PRAGMA mmap_size=0;"));
    m_db.pollWhenBusy(kIndexBusyMs);
    resetLookupCache();
}

std::unique_ptr<MediaArchive> MediaArchive::openWorker(const QString& accountDir) {
    std::unique_ptr<MediaArchive> archive(new MediaArchive(WorkerTag{}, accountDir));
    return archive->isBound() ? std::move(archive) : nullptr;
}

MediaArchive::~MediaArchive() {
    unbindAccount();
}

void MediaArchive::setAutoSavePhotos(bool enabled) {
    if (m_autoSavePhotos == enabled) return;
    m_autoSavePhotos = enabled;
    Zalos::Core::AppSettings::writeBool(QStringLiteral("mediaArchive/autoSavePhotos"), enabled);
    emit settingsChanged();
    if (enabled) schedulePump();
}

void MediaArchive::setAutoSaveVoice(bool enabled) {
    if (m_autoSaveVoice == enabled) return;
    m_autoSaveVoice = enabled;
    Zalos::Core::AppSettings::writeBool(QStringLiteral("mediaArchive/autoSaveVoice"), enabled);
    emit settingsChanged();
    if (enabled) schedulePump();
}

void MediaArchive::setAutoSaveVideos(bool enabled) {
    if (m_autoSaveVideos == enabled) return;
    m_autoSaveVideos = enabled;
    Zalos::Core::AppSettings::writeBool(QStringLiteral("mediaArchive/autoSaveVideos"), enabled);
    emit settingsChanged();
    if (enabled) schedulePump();
}

void MediaArchive::setAutoSaveFiles(bool enabled) {
    if (m_autoSaveFiles == enabled) return;
    m_autoSaveFiles = enabled;
    Zalos::Core::AppSettings::writeBool(QStringLiteral("mediaArchive/autoSaveFiles"), enabled);
    emit settingsChanged();
    if (enabled) schedulePump();
}

void MediaArchive::setMaxAutoSaveMb(int mb) {
    mb = qBound(0, mb, 500);
    if (m_maxAutoSaveMb == mb) return;
    const int prev = m_maxAutoSaveMb;
    m_maxAutoSaveMb = mb;
    Zalos::Core::AppSettings::writeInt(QStringLiteral("mediaArchive/maxAutoSaveMb"), mb);
    emit settingsChanged();
    if (isBound() && (mb == 0 || (prev > 0 && mb > prev))) {
        Db::Query q(m_db);
        q.prepare(QStringLiteral(
            "UPDATE media_queue SET state = 'pending', next_retry_ms = 0 "
            "WHERE state = 'skipped_size' AND (:unlimited = 1 OR expected_bytes <= :limit);"));
        q.bindValue(QStringLiteral(":unlimited"), mb == 0 ? 1 : 0);
        q.bindValue(QStringLiteral(":limit"), qint64(mb) * kMb);
        q.exec();
        refreshStatsNow();
        schedulePump();
    }
}

QString MediaArchive::accountHashOf(const QString& uid) {
    if (uid.trimmed().isEmpty()) return {};
    const QByteArray digest = QCryptographicHash::hash(uid.trimmed().toUtf8(), QCryptographicHash::Sha256).toHex();
    return QString::fromLatin1(digest.left(32));
}

QString MediaArchive::urlHashOf(const QString& url) {
    return QString::fromLatin1(QCryptographicHash::hash(url.toUtf8(), QCryptographicHash::Sha256).toHex().left(32));
}

bool MediaArchive::closePartFile(QFile& out, bool writesOk) {
    const bool flushed = out.flush();
    out.close();
    return writesOk && flushed;
}

bool MediaArchive::isAllowedCdnUrl(const QUrl& url, bool allowLoopback) {
    if (!url.isValid() || !url.userInfo().isEmpty()) return false;
    const QString scheme = url.scheme().toLower();
    const QString host = url.host().toLower();
    if (host.isEmpty()) return false;
    const QString path = url.path().toLower();
    if (path.contains(QStringLiteral("/renewmedia"))) return false;
    if (allowLoopback && scheme == QLatin1String("http")
        && (host == QLatin1String("127.0.0.1") || host == QLatin1String("localhost"))) {
        return true;
    }
    if (scheme != QLatin1String("https")) return false;
    return hostMatchesDomain(host, QStringLiteral("zdn.vn"))
        || hostMatchesDomain(host, QStringLiteral("zadn.vn"))
        || hostMatchesDomain(host, QStringLiteral("dlmd.me"))
        || hostMatchesDomain(host, QStringLiteral("dlfl.vn"))
        || hostMatchesDomain(host, QStringLiteral("dlfl.me"))
        || hostMatchesDomain(host, QStringLiteral("zaloapp.com"))
        || hostMatchesDomain(host, QStringLiteral("zalo.me"));
}

QString MediaArchive::baseDirectory() const {
    if (!m_baseDirOverride.isEmpty()) return m_baseDirOverride;
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/media");
}

QString MediaArchive::cacheDirectory() const {
    if (!m_cacheDirOverride.isEmpty()) return m_cacheDirOverride;
    return QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
}

QString MediaArchive::indexDatabasePath() const {
    if (m_accountDir.isEmpty()) return {};
    return QDir(m_accountDir).filePath(QStringLiteral("media_index.db"));
}

bool MediaArchive::isKindEnabled(const QString& kind) const {
    if (kind == QLatin1String("photos")) return m_autoSavePhotos;
    if (kind == QLatin1String("voice")) return m_autoSaveVoice;
    if (kind == QLatin1String("videos")) return m_autoSaveVideos;
    if (kind == QLatin1String("files")) return m_autoSaveFiles;
    return false;
}

bool MediaArchive::bindAccount(const QString& uid) {
    if (uid.trimmed().isEmpty()) return false;
    if (m_uid == uid.trimmed() && m_db.isOpen()) return true;
    unbindAccount();
    m_uid = uid.trimmed();
    m_accountHash = accountHashOf(m_uid);
    m_accountDir = QDir(baseDirectory()).filePath(m_accountHash);
    QDir().mkpath(m_accountDir);
    for (const QString& sub : {QStringLiteral("photos"), QStringLiteral("videos"), QStringLiteral("files"), QStringLiteral("voice")}) {
        QDir().mkpath(QDir(m_accountDir).filePath(sub));
    }
    if (!openIndexDatabase()) {
        unbindAccount();
        return false;
    }
    resetLookupCache();
    refreshStatsNow();
    schedulePump(100);
    return true;
}

void MediaArchive::unbindAccount() {
    if (m_pumpTimer) m_pumpTimer->stop();
    const QList<QNetworkReply*> replies = m_activeReplies.values();
    m_activeReplies.clear();
    m_inFlight.clear();
    m_removedIds.clear();
    m_removedOrder.clear();
    m_rescueFailed.clear();
    closeIndexDatabase();
    for (QNetworkReply* reply : replies) {
        if (reply) reply->abort();
    }
    {
        QMutexLocker locker(&m_lookupMutex);
        m_lookupCache.clear();
        ++m_lookupGen;
        ++m_lookupMissEpoch;
        m_lookupRoot.clear();
        m_lookupDbPath.clear();
    }
    m_uid.clear();
    m_accountHash.clear();
    m_accountDir.clear();
    ++m_statsSeq;
    m_totalBytes = 0;
    m_totalFiles = 0;
    m_pendingCount = 0;
    emit statsChanged();
}

bool MediaArchive::openIndexDatabase() {
    const QString path = indexDatabasePath();
    if (path.isEmpty()) return false;
    resetCachedQueries();
    m_db = Db::Database::open(path, Db::OpenMode::ReadWriteCreate);
    if (!m_db.isOpen()) return false;
    QFile::setPermissions(path, QFileDevice::ReadOwner | QFileDevice::WriteOwner);
    Db::Query q(m_db);
    q.exec(QStringLiteral("PRAGMA journal_mode=WAL;"));
    q.exec(QStringLiteral("PRAGMA synchronous=NORMAL;"));
    m_db.pollWhenBusy(kIndexBusyMs);
    q.exec(QStringLiteral("PRAGMA temp_store=MEMORY;"));
    q.exec(QStringLiteral("PRAGMA cache_size=-2048;"));
    q.exec(QStringLiteral("PRAGMA mmap_size=0;"));
    q.exec(QStringLiteral("CREATE TABLE IF NOT EXISTS media_items ("
                          "url_hash TEXT PRIMARY KEY, "
                          "url TEXT NOT NULL, "
                          "msg_id TEXT NOT NULL, "
                          "cli_msg_id TEXT NOT NULL DEFAULT '', "
                          "conv_id TEXT NOT NULL, "
                          "kind TEXT NOT NULL, "
                          "local_path TEXT NOT NULL, "
                          "file_name TEXT NOT NULL DEFAULT '', "
                          "size_bytes INTEGER NOT NULL DEFAULT 0, "
                          "msg_ts INTEGER NOT NULL DEFAULT 0, "
                          "created_at INTEGER NOT NULL DEFAULT 0);"));
    q.exec(QStringLiteral("CREATE INDEX IF NOT EXISTS idx_media_items_msg ON media_items(msg_id);"));
    q.exec(QStringLiteral("CREATE INDEX IF NOT EXISTS idx_media_items_cli ON media_items(cli_msg_id) WHERE cli_msg_id <> '';"));
    q.exec(QStringLiteral("CREATE INDEX IF NOT EXISTS idx_media_items_conv ON media_items(conv_id);"));
    q.exec(QStringLiteral("CREATE INDEX IF NOT EXISTS idx_media_items_kind ON media_items(kind);"));
    q.exec(QStringLiteral("CREATE TABLE IF NOT EXISTS media_queue ("
                          "url_hash TEXT PRIMARY KEY, "
                          "url TEXT NOT NULL, "
                          "msg_id TEXT NOT NULL, "
                          "cli_msg_id TEXT NOT NULL DEFAULT '', "
                          "conv_id TEXT NOT NULL, "
                          "kind TEXT NOT NULL, "
                          "file_name TEXT NOT NULL DEFAULT '', "
                          "expected_bytes INTEGER NOT NULL DEFAULT 0, "
                          "msg_ts INTEGER NOT NULL DEFAULT 0, "
                          "attempts INTEGER NOT NULL DEFAULT 0, "
                          "next_retry_ms INTEGER NOT NULL DEFAULT 0, "
                          "state TEXT NOT NULL DEFAULT 'pending');"));
    q.exec(QStringLiteral("DROP INDEX IF EXISTS idx_media_queue_due;"));
    q.exec(QStringLiteral("CREATE INDEX IF NOT EXISTS idx_media_queue_pick ON media_queue(state, msg_ts DESC, next_retry_ms, kind);"));
    q.exec(QStringLiteral("CREATE INDEX IF NOT EXISTS idx_media_queue_msg ON media_queue(msg_id);"));
    q.exec(QStringLiteral("CREATE INDEX IF NOT EXISTS idx_media_queue_cli ON media_queue(cli_msg_id) WHERE cli_msg_id <> '';"));
    q.exec(QStringLiteral("CREATE INDEX IF NOT EXISTS idx_media_queue_conv ON media_queue(conv_id);"));
    if (Zalos::Core::Network::Curl::available()) {
        const int version = q.exec(QStringLiteral("PRAGMA user_version;")) && q.next() ? static_cast<int>(q.int64At(0)) : 0;
        if (version < kQueueVersionCurlRetry
            && q.exec(QStringLiteral("UPDATE media_queue SET state = 'pending', attempts = 0, next_retry_ms = 0 WHERE state = 'failed';"))) {
            q.exec(QStringLiteral("PRAGMA user_version = %1;").arg(kQueueVersionCurlRetry));
        }
    }
    return true;
}

void MediaArchive::resetCachedQueries() {
    for (auto& q : m_rekeyQueries) q.reset();
    m_pathByHashQuery.reset();
    m_deleteByHashQuery.reset();
    m_upsertQueueQuery.reset();
}

void MediaArchive::closeIndexDatabase() {
    m_batchDepth = 0;
    m_batchOpen = false;
    resetCachedQueries();
    m_db.close();
}

void MediaArchive::beginBatch() {
    if (m_batchDepth++ == 0 && m_db.isOpen()) m_batchOpen = m_db.transaction();
}

void MediaArchive::endBatch() {
    if (m_batchDepth == 0 || --m_batchDepth > 0) return;
    if (m_batchOpen && m_db.isOpen() && !m_db.commit()) m_db.rollback();
    m_batchOpen = false;
    QMutexLocker locker(&m_lookupMutex);
    ++m_lookupGen;
    ++m_lookupMissEpoch;
}

QByteArray MediaArchive::lookupKey(const QString& url) {
    return QCryptographicHash::hash(url.toUtf8(), QCryptographicHash::Sha256).left(16);
}

void MediaArchive::resetLookupCache() {
    QMutexLocker locker(&m_lookupMutex);
    m_lookupCache.clear();
    ++m_lookupGen;
    ++m_lookupMissEpoch;
    m_lookupRoot = m_accountDir;
    m_lookupDbPath = indexDatabasePath();
}

void MediaArchive::shrinkMemory() {
    {
        QMutexLocker locker(&m_lookupMutex);
        m_lookupCache.clear();
        ++m_lookupGen;
    }
    if (m_db.isOpen()) {
        Db::Query q(m_db);
        q.exec(QStringLiteral("PRAGMA shrink_memory;"));
    }
}

void MediaArchive::rememberLookup(const QString& url, const QString& rel) {
    QMutexLocker locker(&m_lookupMutex);
    ++m_lookupGen;
    m_lookupCache.insert(lookupKey(url), new LookupEntry{rel, 0});
}

void MediaArchive::forgetLookups(const QStringList& urls) {
    QMutexLocker locker(&m_lookupMutex);
    ++m_lookupGen;
    for (const QString& u : urls) m_lookupCache.remove(lookupKey(u));
}

QString MediaArchive::readLookupRow(const QByteArray& key, const QString& dbPath) const {
    m_lookupDbReads.fetch_add(1);
    const QString hash = QString::fromLatin1(key.toHex());
    const auto readFrom = [&hash](const Db::Database& db) -> QString {
        Db::Query q(db);
        q.prepare(QStringLiteral("SELECT local_path FROM media_items WHERE url_hash = :h LIMIT 1;"));
        q.bindValue(QStringLiteral(":h"), hash);
        return q.exec() && q.next() ? q.textAt(0) : QString();
    };
    if (QThread::currentThread() == thread()) return m_db.isOpen() ? readFrom(m_db) : QString();
    if (dbPath.isEmpty()) return {};
    QString rel;
    {
        Db::Database db = Db::Database::open(dbPath, Db::OpenMode::ReadOnly, 5000);
        if (db.isOpen()) {
            rel = readFrom(db);
            db.close();
        }
    }
    return rel;
}

QString MediaArchive::localPathForUrl(const QString& url) const {
    if (url.isEmpty()) return {};
    const QByteArray key = lookupKey(url);
    QMutexLocker locker(&m_lookupMutex);
    const QString root = m_lookupRoot;
    if (root.isEmpty()) return {};
    QString rel;
    if (const LookupEntry* cached = m_lookupCache.object(key)) {
        if (cached->rel.isEmpty() && cached->missEpoch == m_lookupMissEpoch) return {};
        rel = cached->rel;
    }
    if (rel.isEmpty()) {
        const quint64 gen = m_lookupGen;
        const quint64 missEpoch = m_lookupMissEpoch;
        const QString dbPath = m_lookupDbPath;
        locker.unlock();
        rel = readLookupRow(key, dbPath);
        locker.relock();
        if (m_lookupGen == gen && m_lookupRoot == root) {
            m_lookupCache.insert(key, new LookupEntry{rel, missEpoch});
        }
    }
    locker.unlock();
    if (rel.isEmpty()) return {};
    const QString path = QFileInfo(rel).isAbsolute() ? rel : QDir(root).filePath(rel);
    if (QFileInfo::exists(path)) return path;
    return {};
}

QStringList MediaArchive::rekeyStatements() {
    QStringList statements;
    for (const QLatin1String table : {QLatin1String("media_items"), QLatin1String("media_queue")}) {
        for (const QLatin1String match : {QLatin1String("cli_msg_id = :cli AND cli_msg_id <> ''"),
                                          QLatin1String("msg_id = :cli")}) {
            statements << QStringLiteral("UPDATE %1 SET msg_id = :new_id WHERE %2 AND +conv_id = :conv AND msg_id <> :new_id;")
                              .arg(table, match);
        }
    }
    return statements;
}

void MediaArchive::rekeyMessage(const QString& convId, const QString& cliMsgId, const QString& newMsgId) {
    if (!m_db.isOpen() || convId.isEmpty() || newMsgId.isEmpty()) return;
    if (cliMsgId.isEmpty() || cliMsgId == QLatin1String("0") || cliMsgId == newMsgId) return;
    static const QStringList statements = rekeyStatements();
    Q_ASSERT(statements.size() == kRekeyStatementCount);
    for (int i = 0; i < kRekeyStatementCount && i < statements.size(); ++i) {
        Db::Query& q = Db::cached(m_rekeyQueries[i], m_db, statements.at(i));
        q.bindValue(QStringLiteral(":new_id"), newMsgId);
        q.bindValue(QStringLiteral(":conv"), convId);
        q.bindValue(QStringLiteral(":cli"), cliMsgId);
        q.exec();
    }
}

void MediaArchive::enqueueMessage(const QString& convId, const Models::MessageItem& item) {
    if (!isBound() || convId.isEmpty() || item.id.isEmpty() || item.isRecalled) return;
    if (!item.cliMsgId.isEmpty()) rekeyMessage(convId, item.cliMsgId, item.id);
    if (item.expireOn > 0) return;

    const QString t = item.messageType;
    if (t == QLatin1String("image")) {
        const QString thumb = item.mediaUrl;
        const QString full = item.href.isEmpty() ? thumb : item.href;
        if (!full.isEmpty()) queueUrl(convId, item.id, item.cliMsgId, QStringLiteral("photos"), full, QStringLiteral(""), item.fileSize, item.ts);
        if (!thumb.isEmpty() && thumb != full) {
            queueUrl(convId, item.id, item.cliMsgId, QStringLiteral("photos"), thumb, QStringLiteral(""), 0, item.ts);
        }
    } else if (t == QLatin1String("video")) {
        if (!item.href.isEmpty()) queueUrl(convId, item.id, item.cliMsgId, QStringLiteral("videos"), item.href, item.text, item.fileSize, item.ts);
        if (!item.mediaUrl.isEmpty() && item.mediaUrl != item.href) {
            queueUrl(convId, item.id, item.cliMsgId, QStringLiteral("photos"), item.mediaUrl, QStringLiteral(""), 0, item.ts);
        }
    } else if (t == QLatin1String("voice")) {
        const QString audioUrl = item.href.isEmpty() ? item.mediaUrl : item.href;
        if (!audioUrl.isEmpty()) queueUrl(convId, item.id, item.cliMsgId, QStringLiteral("voice"), audioUrl, QStringLiteral(""), item.fileSize, item.ts);
    } else if (t == QLatin1String("file")) {
        const QString fileUrl = item.href.isEmpty() ? item.mediaUrl : item.href;
        const QString name = item.extra.value(QStringLiteral("fileName")).toString().isEmpty()
                                 ? item.text
                                 : item.extra.value(QStringLiteral("fileName")).toString();
        if (!fileUrl.isEmpty()) queueUrl(convId, item.id, item.cliMsgId, QStringLiteral("files"), fileUrl, name, item.fileSize, item.ts);
    }
}

void MediaArchive::scheduleStatsRefresh() {
    if (m_statsTimer) m_statsTimer->start();
    else refreshStatsNow();
}

void MediaArchive::startRescue(const QString& urlHash, const QString& src, const QString& url, const QString& msgId,
                               const QString& cliMsgId, const QString& convId, const QString& kind, const QString& fileName,
                               qint64 expectedBytes, qint64 msgTs) {
    const QString rel = targetPathFor(kind, urlHash, url, fileName);
    const QString dst = containedPath(rel);
    if (dst.isEmpty()) {
        queueUrl(convId, msgId, cliMsgId, kind, url, fileName, expectedBytes, msgTs, false);
        return;
    }
    m_rescuing.insert(urlHash);
    const QString accountDir = m_accountDir;
    QPointer<MediaArchive> self(this);
    QThreadPool::globalInstance()->start([=]() {
        QDir().mkpath(QFileInfo(dst).absolutePath());
        QFile::remove(dst);
        const bool copied = QFile::copy(src, dst);
        if (copied) QFile::setPermissions(dst, QFileDevice::ReadOwner | QFileDevice::WriteOwner);
        const qint64 sz = copied ? QFileInfo(dst).size() : 0;
        QCoreApplication* app = QCoreApplication::instance();
        if (!app) return;
        QMetaObject::invokeMethod(app, [=]() {
            if (!self) return;
            self->m_rescuing.remove(urlHash);
            if (self->m_accountDir != accountDir) {
                QFile::remove(dst);
                return;
            }
            if (sz > 0 && self->insertMediaItem(urlHash, url, msgId, cliMsgId, convId, kind, rel, fileName, sz, msgTs)) {
                self->m_rescueFailed.remove(urlHash);
                self->removeQueueEntry(urlHash);
                self->scheduleStatsRefresh();
                return;
            }
            QFile::remove(dst);
            self->m_rescueFailed.insert(urlHash);
            self->queueUrl(convId, msgId, cliMsgId, kind, url, fileName, expectedBytes, msgTs, false);
        }, Qt::QueuedConnection);
    });
}

void MediaArchive::queueUrl(const QString& convId, const QString& msgId, const QString& cliMsgId, const QString& kind,
                            const QString& url, const QString& fileName, qint64 expectedBytes, qint64 msgTs, bool allowRescue) {
    if (!m_db.isOpen() || url.isEmpty() || !isKindEnabled(kind) || isRemoved(msgId, cliMsgId)) return;
    const QUrl parsed(url);
    if (!isAllowedCdnUrl(parsed, m_allowLoopbackForTesting)) return;
    const QString uHash = urlHashOf(url);

    Db::Query& check = Db::cached(m_pathByHashQuery, m_db,
                                  QStringLiteral("SELECT local_path FROM media_items WHERE url_hash = :h LIMIT 1;"));
    check.bindValue(QStringLiteral(":h"), uHash);
    if (check.exec() && check.next()) {
        const QString rel = check.textAt(0);
        check.finish();
        const QString full = QFileInfo(rel).isAbsolute() ? rel : QDir(m_accountDir).filePath(rel);
        if (QFileInfo::exists(full)) return;
        Db::Query& del = Db::cached(m_deleteByHashQuery, m_db, QStringLiteral("DELETE FROM media_items WHERE url_hash = :h;"));
        del.bindValue(QStringLiteral(":h"), uHash);
        del.exec();
        forgetLookups({url});
    } else {
        check.finish();
    }

    if (m_rescuing.contains(uHash)) return;
    if (allowRescue) {
        const QString src = cacheSourceForUrl(url, kind);
        if (!src.isEmpty()) {
            startRescue(uHash, src, url, msgId, cliMsgId, convId, kind, fileName, expectedBytes, msgTs);
            return;
        }
    }

    const bool hasCap = m_maxAutoSaveMb > 0;
    const qint64 limitBytes = qint64(m_maxAutoSaveMb) * kMb;
    const bool sized = (kind == QLatin1String("videos") || kind == QLatin1String("files"));
    const QString initState = (sized && hasCap && expectedBytes > limitBytes) ? QStringLiteral("skipped_size") : QStringLiteral("pending");

    Db::Query& q = Db::cached(m_upsertQueueQuery, m_db, QStringLiteral(
        "INSERT INTO media_queue (url_hash, url, msg_id, cli_msg_id, conv_id, kind, file_name, expected_bytes, msg_ts, attempts, next_retry_ms, state) "
        "VALUES (:h, :url, :msg, :cli, :conv, :kind, :fname, :exp, :ts, 0, 0, :state) "
        "ON CONFLICT(url_hash) DO UPDATE SET msg_id = excluded.msg_id, conv_id = excluded.conv_id, "
        "cli_msg_id = CASE WHEN excluded.cli_msg_id <> '' THEN excluded.cli_msg_id ELSE media_queue.cli_msg_id END;"));
    q.bindValue(QStringLiteral(":h"), nonNull(uHash));
    q.bindValue(QStringLiteral(":url"), nonNull(url));
    q.bindValue(QStringLiteral(":msg"), nonNull(msgId));
    q.bindValue(QStringLiteral(":cli"), nonNull(cliMsgId));
    q.bindValue(QStringLiteral(":conv"), nonNull(convId));
    q.bindValue(QStringLiteral(":kind"), nonNull(kind));
    q.bindValue(QStringLiteral(":fname"), nonNull(fileName));
    q.bindValue(QStringLiteral(":exp"), expectedBytes);
    q.bindValue(QStringLiteral(":ts"), msgTs);
    q.bindValue(QStringLiteral(":state"), nonNull(initState));
    q.exec();
    if (initState == QLatin1String("pending") && isKindEnabled(kind)) schedulePump();
}

QString MediaArchive::cacheSourceForUrl(const QString& url, const QString& kind) const {
    const QString cache = cacheDirectory();
    if (cache.isEmpty()) return {};
    if (kind == QLatin1String("photos")) {
        const QString hex = QString::fromLatin1(QCryptographicHash::hash(QUrl(url).toEncoded(), QCryptographicHash::Md5).toHex());
        const QString p = cache + QStringLiteral("/avatars/") + hex;
        if (QFileInfo::exists(p) && QFileInfo(p).size() > 0) return p;
    } else if (kind == QLatin1String("videos")) {
        const QString hex = QString::fromLatin1(QCryptographicHash::hash(url.toUtf8(), QCryptographicHash::Sha1).toHex());
        const QDir dir(cache + QStringLiteral("/videos"));
        const QFileInfoList hits = dir.entryInfoList({hex + QStringLiteral(".*")}, QDir::Files | QDir::NoSymLinks);
        for (const QFileInfo& fi : hits) {
            if (fi.size() > 0) return fi.absoluteFilePath();
        }
    }
    return {};
}

bool MediaArchive::isKnownKind(const QString& kind) {
    return kind == QLatin1String("photos") || kind == QLatin1String("videos") || kind == QLatin1String("voice")
           || kind == QLatin1String("files");
}

QString MediaArchive::containedPath(const QString& rel) const {
    if (m_accountDir.isEmpty() || rel.isEmpty()) return {};
    const QString root = QDir::cleanPath(m_accountDir);
    const QString full = QDir::cleanPath(QFileInfo(rel).isAbsolute() ? rel : root + QLatin1Char('/') + rel);
    return full.startsWith(root + QLatin1Char('/')) ? full : QString();
}

QString MediaArchive::targetPathFor(const QString& kind, const QString& urlHash, const QString& url, const QString& fileName) const {
    const QString sub = isKnownKind(kind) ? kind : QStringLiteral("files");
    return sub + QLatin1Char('/') + urlHash + suffixFromUrlOrName(url, fileName, sub);
}

bool MediaArchive::insertMediaItem(const QString& urlHash, const QString& url, const QString& msgId, const QString& cliMsgId,
                                   const QString& convId, const QString& kind, const QString& localPath, const QString& fileName,
                                   qint64 sizeBytes, qint64 msgTs) {
    if (!m_db.isOpen() || isRemoved(msgId, cliMsgId)) return false;
    Db::Query q(m_db);
    q.prepare(QStringLiteral(
        "INSERT OR REPLACE INTO media_items (url_hash, url, msg_id, cli_msg_id, conv_id, kind, local_path, file_name, size_bytes, msg_ts, created_at) "
        "VALUES (:h, :url, :msg, :cli, :conv, :kind, :path, :fname, :sz, :ts, :now);"));
    q.bindValue(QStringLiteral(":h"), nonNull(urlHash));
    q.bindValue(QStringLiteral(":url"), nonNull(url));
    q.bindValue(QStringLiteral(":msg"), nonNull(msgId));
    q.bindValue(QStringLiteral(":cli"), nonNull(cliMsgId));
    q.bindValue(QStringLiteral(":conv"), nonNull(convId));
    q.bindValue(QStringLiteral(":kind"), nonNull(kind));
    q.bindValue(QStringLiteral(":path"), nonNull(localPath));
    q.bindValue(QStringLiteral(":fname"), nonNull(fileName));
    q.bindValue(QStringLiteral(":sz"), sizeBytes);
    q.bindValue(QStringLiteral(":ts"), msgTs);
    q.bindValue(QStringLiteral(":now"), QDateTime::currentMSecsSinceEpoch());
    if (!q.exec()) return false;

    const QString full = QFileInfo(localPath).isAbsolute() ? localPath : QDir(m_accountDir).filePath(localPath);
    rememberLookup(url, localPath);
    emit mediaArchived(url, full);
    return true;
}

void MediaArchive::schedulePump(int delayMs) {
    if (!m_pumpTimer || !isBound()) return;
    if (!m_pumpTimer->isActive() || m_pumpTimer->remainingTime() > delayMs) m_pumpTimer->start(delayMs);
}

QString MediaArchive::pickStatement(const QStringList& quotedKinds, int excludedCount) {
    QString sql = QStringLiteral(
        "SELECT url_hash, url, msg_id, cli_msg_id, conv_id, kind, file_name, expected_bytes, msg_ts, attempts "
        "FROM media_queue WHERE state = 'pending' AND next_retry_ms <= ? AND kind IN (%1) ")
        .arg(quotedKinds.join(QLatin1Char(',')));
    if (excludedCount > 0) {
        sql += QStringLiteral("AND url_hash NOT IN (%1) ")
                   .arg(QStringList(excludedCount, QStringLiteral("?")).join(QLatin1Char(',')));
    }
    sql += QStringLiteral("ORDER BY msg_ts DESC LIMIT 1;");
    return sql;
}

void MediaArchive::pumpQueue() {
    if (!isBound()) return;
    while (m_inFlight.size() < kMaxConcurrentDownloads) {
        QStringList enabledKinds;
        if (m_autoSavePhotos) enabledKinds << QStringLiteral("'photos'");
        if (m_autoSaveVoice) enabledKinds << QStringLiteral("'voice'");
        if (m_autoSaveVideos) enabledKinds << QStringLiteral("'videos'");
        if (m_autoSaveFiles) enabledKinds << QStringLiteral("'files'");
        if (enabledKinds.isEmpty()) break;

        QVariantList binds;
        for (const QString& h : std::as_const(m_inFlight)) binds << h;
        for (const QString& h : std::as_const(m_rescuing)) binds << h;
        const qint64 now = QDateTime::currentMSecsSinceEpoch();

        Db::Query q(m_db);
        q.prepare(pickStatement(enabledKinds, int(binds.size())));
        q.addBindValue(now);
        for (const QVariant& b : binds) q.addBindValue(b);
        if (!q.exec() || !q.next()) break;

        PendingTask task;
        task.urlHash = q.textAt(0);
        task.url = q.textAt(1);
        task.msgId = q.textAt(2);
        task.cliMsgId = q.textAt(3);
        task.convId = q.textAt(4);
        task.kind = q.textAt(5);
        task.fileName = q.textAt(6);
        task.expectedBytes = q.int64At(7);
        task.msgTs = q.int64At(8);
        task.attempts = static_cast<int>(q.int64At(9));

        const QUrl target(task.url);
        if (!isAllowedCdnUrl(target, m_allowLoopbackForTesting)) {
            markQueueState(task.urlHash, QStringLiteral("blocked"), task.attempts, 0);
            continue;
        }
        if (m_sslFailedHosts.contains(target.host().toLower())) {
            markQueueState(task.urlHash, QStringLiteral("failed"), kMaxAttempts, 0);
            continue;
        }
        const QString rescueSrc = m_rescueFailed.contains(task.urlHash) ? QString() : cacheSourceForUrl(task.url, task.kind);
        if (!rescueSrc.isEmpty() && !containedPath(targetPathFor(task.kind, task.urlHash, task.url, task.fileName)).isEmpty()) {
            startRescue(task.urlHash, rescueSrc, task.url, task.msgId, task.cliMsgId, task.convId, task.kind, task.fileName,
                        task.expectedBytes, task.msgTs);
            continue;
        }
        task.attempts += 1;
        static constexpr qint64 kPreFlightBackoffMs[] = {30000, 120000, 600000};
        if (task.attempts >= kMaxAttempts) {
            markQueueState(task.urlHash, QStringLiteral("failed"), task.attempts, 0);
        } else {
            const qint64 delay = kPreFlightBackoffMs[qBound(0, task.attempts - 1, 2)];
            markQueueState(task.urlHash, QStringLiteral("pending"), task.attempts, now + delay);
        }
        m_inFlight.insert(task.urlHash);
        startTask(task, target, kMaxRedirects);
    }
}

void MediaArchive::startTask(const PendingTask& task, const QUrl& requestUrl, int redirectsLeft) {
    if (!m_nam || !isAllowedCdnUrl(requestUrl, m_allowLoopbackForTesting)) {
        m_inFlight.remove(task.urlHash);
        markQueueState(task.urlHash, QStringLiteral("blocked"), task.attempts, 0);
        schedulePump();
        return;
    }

    const QString rel = targetPathFor(task.kind, task.urlHash, task.url, task.fileName);
    const QString destPath = QDir(m_accountDir).filePath(rel);
    const QString partPath = destPath + QStringLiteral(".part");
    QDir().mkpath(QFileInfo(destPath).absolutePath());
    QFile::remove(partPath);
    auto outFile = std::make_shared<QFile>(partPath);
    if (!outFile->open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        m_inFlight.remove(task.urlHash);
        markQueueState(task.urlHash, QStringLiteral("failed"), task.attempts + 1, 0);
        schedulePump();
        return;
    }

    QNetworkRequest req(requestUrl);
    req.setAttribute(QNetworkRequest::CookieLoadControlAttribute, QNetworkRequest::Manual);
    req.setAttribute(QNetworkRequest::CookieSaveControlAttribute, QNetworkRequest::Manual);
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
    req.setTransferTimeout(30000);
    req.setRawHeader("User-Agent", "Mozilla/5.0 (X11; Linux x86_64) Zalos/1.3");

    QNetworkReply* reply = m_nam->get(req);
    m_activeReplies.insert(reply);
    const QString requestHost = requestUrl.host().toLower();
    connect(reply, &QNetworkReply::sslErrors, this, [this, requestHost](const QList<QSslError>&) {
        if (!requestHost.isEmpty()) m_sslFailedHosts.insert(requestHost);
    });
    const bool enforceCap = (m_maxAutoSaveMb > 0) && (task.kind == QLatin1String("videos") || task.kind == QLatin1String("files"));
    const qint64 maxBytes = qint64(m_maxAutoSaveMb) * kMb;
    auto writtenBytes = std::make_shared<qint64>(0);
    auto sizeExceeded = std::make_shared<bool>(false);
    auto writeFailed = std::make_shared<bool>(false);
    QPointer<MediaArchive> self(this);

    connect(reply, &QNetworkReply::metaDataChanged, reply, [reply, enforceCap, maxBytes, sizeExceeded]() {
        if (!enforceCap || *sizeExceeded) return;
        const QVariant redir = reply->attribute(QNetworkRequest::RedirectionTargetAttribute);
        if (redir.isValid() && !redir.toUrl().isEmpty()) return;
        const qint64 contentLen = reply->header(QNetworkRequest::ContentLengthHeader).toLongLong();
        if (contentLen > maxBytes) {
            *sizeExceeded = true;
            reply->abort();
        }
    });

    connect(reply, &QNetworkReply::readyRead, reply, [reply, outFile, enforceCap, maxBytes, writtenBytes, sizeExceeded, writeFailed]() {
        const QVariant redir = reply->attribute(QNetworkRequest::RedirectionTargetAttribute);
        if (redir.isValid() && !redir.toUrl().isEmpty()) return;
        const QByteArray chunk = reply->readAll();
        if (chunk.isEmpty() || *writeFailed) return;
        if (enforceCap && (*writtenBytes + chunk.size()) > maxBytes) {
            *sizeExceeded = true;
            reply->abort();
            return;
        }
        if (outFile->write(chunk) != chunk.size()) {
            *writeFailed = true;
            reply->abort();
            return;
        }
        *writtenBytes += chunk.size();
    });

    connect(reply, &QNetworkReply::finished, this,
            [self, reply, task, rel, destPath, partPath, outFile, redirectsLeft, enforceCap, maxBytes, writtenBytes, sizeExceeded,
             writeFailed]() {
        if (self) self->m_activeReplies.remove(reply);
        reply->deleteLater();
        const QVariant redir = reply->attribute(QNetworkRequest::RedirectionTargetAttribute);
        const bool hasRedirect = redir.isValid() && !redir.toUrl().isEmpty();
        if (self && self->isBound() && !(*sizeExceeded) && !hasRedirect && !(*writeFailed)) {
            const QByteArray tail = reply->readAll();
            if (!tail.isEmpty()) {
                if (enforceCap && (*writtenBytes + tail.size()) > maxBytes) {
                    *sizeExceeded = true;
                } else if (outFile->write(tail) == tail.size()) {
                    *writtenBytes += tail.size();
                } else {
                    *writeFailed = true;
                }
            }
        }
        const bool fileComplete = MediaArchive::closePartFile(*outFile, !*writeFailed);
        if (!self || !self->isBound()) {
            QFile::remove(partPath);
            return;
        }
        self->m_inFlight.remove(task.urlHash);

        if (hasRedirect) {
            QFile::remove(partPath);
            const QUrl nextUrl = reply->url().resolved(redir.toUrl());
            if (redirectsLeft > 0 && MediaArchive::isAllowedCdnUrl(nextUrl, self->m_allowLoopbackForTesting)) {
                self->m_inFlight.insert(task.urlHash);
                self->startTask(task, nextUrl, redirectsLeft - 1);
                return;
            }
            self->markQueueState(task.urlHash, QStringLiteral("blocked"), task.attempts, 0);
            self->schedulePump();
            return;
        }

        if (*sizeExceeded) {
            QFile::remove(partPath);
            self->markQueueState(task.urlHash, QStringLiteral("skipped_size"), task.attempts, 0);
            self->scheduleStatsRefresh();
            self->schedulePump();
            return;
        }

        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (!fileComplete || reply->error() != QNetworkReply::NoError || (status >= 400)) {
            QFile::remove(partPath);
            if (status == 403 || status == 404 || status == 410) {
                self->markQueueState(task.urlHash, QStringLiteral("gone"), task.attempts, 0);
            } else if (reply->error() == QNetworkReply::SslHandshakeFailedError
                       || self->m_sslFailedHosts.contains(reply->url().host().toLower())) {
                self->m_sslFailedHosts.insert(reply->url().host().toLower());
                self->markQueueState(task.urlHash, QStringLiteral("failed"), kMaxAttempts, 0);
            } else {
                const int nextAttempts = task.attempts;
                if (nextAttempts >= kMaxAttempts) {
                    self->markQueueState(task.urlHash, QStringLiteral("failed"), nextAttempts, 0);
                } else {
                    static constexpr qint64 kBackoffMs[] = {30000, 120000, 600000};
                    const qint64 delay = kBackoffMs[qBound(0, nextAttempts - 1, 2)];
                    self->markQueueState(task.urlHash, QStringLiteral("pending"), nextAttempts,
                                         QDateTime::currentMSecsSinceEpoch() + delay);
                }
            }
            self->scheduleStatsRefresh();
            self->schedulePump();
            return;
        }

        const qint64 finalSize = QFileInfo(partPath).size();
        if (finalSize <= 0) {
            QFile::remove(partPath);
            self->markQueueState(task.urlHash, QStringLiteral("failed"), task.attempts + 1, 0);
            self->scheduleStatsRefresh();
            self->schedulePump();
            return;
        }

        PendingTask owner = task;
        if (!self->claimQueueOwner(&owner)) {
            QFile::remove(partPath);
            self->scheduleStatsRefresh();
            self->schedulePump();
            return;
        }
        QFile::remove(destPath);
        if (!QFile::rename(partPath, destPath)) {
            QFile::remove(partPath);
            self->markQueueState(task.urlHash, QStringLiteral("failed"), task.attempts + 1, 0);
            self->schedulePump();
            return;
        }
        QFile::setPermissions(destPath, QFileDevice::ReadOwner | QFileDevice::WriteOwner);
        if (self->insertMediaItem(owner.urlHash, owner.url, owner.msgId, owner.cliMsgId, owner.convId, owner.kind, rel,
                                  owner.fileName, finalSize, owner.msgTs)) {
            self->removeQueueEntry(task.urlHash);
        } else {
            QFile::remove(destPath);
        }
        self->scheduleStatsRefresh();
        self->schedulePump();
    });
}

void MediaArchive::markQueueState(const QString& urlHash, const QString& state, int attempts, qint64 nextRetryMs) {
    if (!m_db.isOpen()) return;
    Db::Query q(m_db);
    q.prepare(QStringLiteral("UPDATE media_queue SET state = :st, attempts = :att, next_retry_ms = :nxt WHERE url_hash = :h;"));
    q.bindValue(QStringLiteral(":st"), state);
    q.bindValue(QStringLiteral(":att"), attempts);
    q.bindValue(QStringLiteral(":nxt"), nextRetryMs);
    q.bindValue(QStringLiteral(":h"), urlHash);
    q.exec();
}

void MediaArchive::removeQueueEntry(const QString& urlHash) {
    if (!m_db.isOpen()) return;
    Db::Query q(m_db);
    q.prepare(QStringLiteral("DELETE FROM media_queue WHERE url_hash = :h;"));
    q.bindValue(QStringLiteral(":h"), urlHash);
    q.exec();
}

void MediaArchive::removeFilesForWhere(const QString& whereClause, const QVariantList& binds) {
    if (!m_db.isOpen()) return;
    QStringList hashes;
    QStringList urls;
    QStringList paths;
    {
        Db::Query sel(m_db);
        sel.prepare(QStringLiteral("SELECT url_hash, url, local_path FROM media_items WHERE ") + whereClause + QLatin1Char(';'));
        for (const QVariant& b : binds) sel.addBindValue(b);
        if (sel.exec()) {
            while (sel.next()) {
                hashes << sel.textAt(0);
                urls << sel.textAt(1);
                const QString rel = sel.textAt(2);
                paths << containedPath(rel);
            }
        }
    }

    for (const QString& p : paths) {
        if (p.isEmpty()) continue;
        QFile::remove(p);
        QFile::remove(p + QStringLiteral(".part"));
    }

    Db::Query delItems(m_db);
    delItems.prepare(QStringLiteral("DELETE FROM media_items WHERE ") + whereClause + QLatin1Char(';'));
    for (const QVariant& b : binds) delItems.addBindValue(b);
    delItems.exec();

    Db::Query delQueue(m_db);
    delQueue.prepare(QStringLiteral("DELETE FROM media_queue WHERE ") + whereClause + QLatin1Char(';'));
    for (const QVariant& b : binds) delQueue.addBindValue(b);
    delQueue.exec();

    if (!urls.isEmpty()) forgetLookups(urls);
    scheduleStatsRefresh();
}

bool MediaArchive::isRemoved(const QString& msgId, const QString& cliMsgId) const {
    return (!msgId.isEmpty() && m_removedIds.contains(msgId)) || (!cliMsgId.isEmpty() && m_removedIds.contains(cliMsgId));
}

bool MediaArchive::claimQueueOwner(PendingTask* task) const {
    if (!m_db.isOpen() || !task) return false;
    Db::Query q(m_db);
    q.prepare(QStringLiteral("SELECT msg_id, cli_msg_id, conv_id, msg_ts FROM media_queue WHERE url_hash = :h;"));
    q.bindValue(QStringLiteral(":h"), task->urlHash);
    if (!q.exec() || !q.next()) return false;
    task->msgId = q.textAt(0);
    task->cliMsgId = q.textAt(1);
    task->convId = q.textAt(2);
    task->msgTs = q.int64At(3);
    return !isRemoved(task->msgId, task->cliMsgId);
}

void MediaArchive::removeForMessage(const QString& convId, const QString& msgId, const QString& cliMsgId) {
    if (!m_db.isOpen() || convId.isEmpty() || (msgId.isEmpty() && cliMsgId.isEmpty())) return;
    rememberRemoved(msgId);
    rememberRemoved(cliMsgId);
    QStringList ids;
    for (const QString& id : {msgId, cliMsgId}) {
        if (!id.isEmpty() && !ids.contains(id)) ids << id;
    }
    for (const QString& id : std::as_const(ids)) {
        removeFilesForWhere(QStringLiteral("conv_id = ? AND msg_id = ?"), {convId, id});
        removeFilesForWhere(QStringLiteral("conv_id = ? AND cli_msg_id <> '' AND cli_msg_id = ?"), {convId, id});
    }
}

void MediaArchive::rememberRemoved(const QString& id) {
    if (id.isEmpty() || m_removedIds.contains(id)) return;
    m_removedIds.insert(id);
    m_removedOrder.append(id);
    while (m_removedOrder.size() > kMaxRemovedIds) m_removedIds.remove(m_removedOrder.takeFirst());
}

bool MediaArchive::reassignMessage(const QString& fromMsgId, const QString& toMsgId) {
    if (!m_db.isOpen() || fromMsgId.isEmpty() || toMsgId.isEmpty()) return false;
    Db::Query q(m_db);
    q.prepare(QStringLiteral("UPDATE media_items SET msg_id = :to WHERE msg_id = :from;"));
    q.bindValue(QStringLiteral(":to"), toMsgId);
    q.bindValue(QStringLiteral(":from"), fromMsgId);
    return q.exec();
}

void MediaArchive::removeForConversation(const QString& convId) {
    if (!m_db.isOpen() || convId.isEmpty()) return;
    removeFilesForWhere(QStringLiteral("conv_id = ?"), {convId});
}

void MediaArchive::removeForConversations(const QStringList& convIds) {
    if (!m_db.isOpen()) return;
    beginBatch();
    for (const QString& id : convIds) {
        if (!id.isEmpty()) removeFilesForWhere(QStringLiteral("conv_id = ?"), {id});
    }
    endBatch();
}

QVector<MediaArchive::ConversationUsage> MediaArchive::conversationUsage() const {
    QVector<ConversationUsage> out;
    if (!m_db.isOpen()) return out;
    Db::Query q(m_db);
    if (!q.exec(QStringLiteral("SELECT conv_id, COUNT(*), COALESCE(SUM(size_bytes), 0) AS bytes FROM media_items "
                               "WHERE conv_id <> '' GROUP BY conv_id ORDER BY bytes DESC, conv_id ASC;"))) {
        return out;
    }
    while (q.next()) {
        out.append(ConversationUsage{q.textAt(0), q.int64At(2), static_cast<int>(q.int64At(1))});
    }
    return out;
}

void MediaArchive::clearArchive() {
    if (!isBound()) return;
    const QList<QNetworkReply*> replies = m_activeReplies.values();
    for (QNetworkReply* reply : replies) {
        if (reply) reply->abort();
    }
    m_activeReplies.clear();
    m_inFlight.clear();

    Db::Query q(m_db);
    q.exec(QStringLiteral("DELETE FROM media_items;"));
    q.exec(QStringLiteral("DELETE FROM media_queue;"));
    resetLookupCache();
    for (const QString& sub : {QStringLiteral("photos"), QStringLiteral("videos"), QStringLiteral("files"), QStringLiteral("voice")}) {
        QDir(QDir(m_accountDir).filePath(sub)).removeRecursively();
        QDir().mkpath(QDir(m_accountDir).filePath(sub));
    }
    scheduleStatsRefresh();
}

namespace {
MediaArchive::Stats readStats(const Db::Database& db) {
    MediaArchive::Stats out;
    for (const QString& k : {QStringLiteral("photos"), QStringLiteral("videos"), QStringLiteral("files"), QStringLiteral("voice")}) {
        out.kinds.insert(k, QVariantMap{{QStringLiteral("bytes"), qint64(0)}, {QStringLiteral("count"), 0}});
    }
    if (!db.isOpen()) return out;
    Db::Query q(db);
    if (q.exec(QStringLiteral("SELECT kind, COUNT(*), COALESCE(SUM(size_bytes), 0) FROM media_items GROUP BY kind;"))) {
        while (q.next()) {
            const int count = static_cast<int>(q.int64At(1));
            const qint64 bytes = q.int64At(2);
            out.files += count;
            out.bytes += bytes;
            out.kinds.insert(q.textAt(0), QVariantMap{{QStringLiteral("bytes"), bytes}, {QStringLiteral("count"), count}});
        }
    }
    Db::Query pending(db);
    if (pending.exec(QStringLiteral("SELECT COUNT(*) FROM media_queue WHERE state = 'pending';")) && pending.next()) {
        out.pending = static_cast<int>(pending.int64At(0));
    }
    return out;
}
}

MediaArchive::Stats MediaArchive::statsAt(const QString& indexPath) {
    if (indexPath.isEmpty() || !QFileInfo::exists(indexPath)) return readStats(Db::Database());
    return readStats(Db::Database::open(indexPath, Db::OpenMode::ReadOnly));
}

void MediaArchive::applyStatsRead(quint64 seq, const Stats& stats) {
    if (seq != m_statsSeq) return;
    const bool changed = m_totalBytes != stats.bytes || m_totalFiles != stats.files || m_pendingCount != stats.pending;
    m_totalBytes = stats.bytes;
    m_totalFiles = stats.files;
    m_pendingCount = stats.pending;
    if (changed) emit statsChanged();
}

void MediaArchive::refreshStatsNow() {
    const quint64 seq = beginStatsRead();
    applyStatsRead(seq, readStats(m_db));
}

void MediaArchive::refreshStatsAsync() {
    const quint64 seq = beginStatsRead();
    runInBackground<Stats>(
        this, [path = indexDatabasePath()]() { return statsAt(path); },
        [this, seq](const Stats& stats) { applyStatsRead(seq, stats); });
}

bool MediaArchive::snapshotIndexTo(const QString& destPath) {
    if (!m_db.isOpen() || destPath.isEmpty()) return false;
    QFile::remove(destPath);
    Db::Query q(m_db);
    q.prepare(QStringLiteral("VACUUM INTO :path;"));
    q.bindValue(QStringLiteral(":path"), destPath);
    return q.exec();
}

QVector<MediaArchive::MediaEntry> MediaArchive::listEntries(const QSet<QString>& kinds) const {
    QVector<MediaEntry> out;
    if (!m_db.isOpen() || kinds.isEmpty()) return out;
    QStringList placeholders;
    for (int i = 0; i < kinds.size(); ++i) placeholders << QStringLiteral("?");
    Db::Query q(m_db);
    q.prepare(QStringLiteral(
        "SELECT url_hash, url, msg_id, cli_msg_id, conv_id, kind, local_path, file_name, size_bytes, msg_ts, created_at "
        "FROM media_items WHERE kind IN (%1) ORDER BY msg_ts ASC, url_hash ASC;").arg(placeholders.join(QLatin1Char(','))));
    for (const QString& k : kinds) q.addBindValue(k);
    if (!q.exec()) return out;
    while (q.next()) {
        MediaEntry e;
        e.urlHash = q.textAt(0);
        e.url = q.textAt(1);
        e.msgId = q.textAt(2);
        e.cliMsgId = q.textAt(3);
        e.convId = q.textAt(4);
        e.kind = q.textAt(5);
        e.localPath = q.textAt(6);
        e.fileName = q.textAt(7);
        e.sizeBytes = q.int64At(8);
        e.msgTs = q.int64At(9);
        e.createdAt = q.int64At(10);
        out.append(std::move(e));
    }
    return out;
}

void MediaArchive::reloadAfterImport() {
    if (!isBound()) return;
    resetLookupCache();
    refreshStatsAsync();
}

int MediaArchive::mergeImportedMedia(const QString& extractedDir, const QString& importedIndexPath,
                                     const std::atomic<bool>* cancel, const std::function<void(qreal)>& progress) {
    if (!isBound() || !QFileInfo::exists(importedIndexPath)) return 0;
    int merged = 0;
    {
        Db::Database impDb = Db::Database::open(importedIndexPath, Db::OpenMode::ReadOnly);
        if (impDb.isOpen()) {
            Db::Query q(impDb);
            q.exec(QStringLiteral("PRAGMA trusted_schema=OFF;"));
            const bool intact = q.exec(QStringLiteral("PRAGMA quick_check;")) && q.next()
                                && q.textAt(0) == QLatin1String("ok");
            const qint64 total = intact && progress && q.exec(QStringLiteral("SELECT COUNT(*) FROM media_items;")) && q.next()
                                     ? q.int64At(0) : 0;
            qint64 done = 0;
            if (intact && q.exec(QStringLiteral(
                    "SELECT url_hash, url, msg_id, cli_msg_id, conv_id, kind, local_path, file_name, msg_ts "
                    "FROM media_items;"))) {
                while (q.next()) {
                    if (cancel && cancel->load()) break;
                    if (total > 0) progress(qMin(1.0, qreal(++done) / qreal(total)));
                    const QString uHash = q.textAt(0);
                    const QString url = q.textAt(1);
                    const QString msgId = q.textAt(2);
                    const QString cliId = q.textAt(3);
                    const QString convId = q.textAt(4);
                    const QString kind = q.textAt(5);
                    const QString rel = q.textAt(6);
                    const QString fileName = q.textAt(7);
                    const qint64 msgTs = q.int64At(8);
                    if (rel.contains(QStringLiteral("..")) || QFileInfo(rel).isAbsolute()) continue;
                    if (!kind.isEmpty() && !isKnownKind(kind)) continue;
                    if (url.isEmpty() || uHash != urlHashOf(url)) continue;
                    const QString srcFile = QDir(extractedDir).filePath(QStringLiteral("media/") + rel);
                    if (!QFileInfo::exists(srcFile)) continue;

                    Db::Query chk(m_db);
                    chk.prepare(QStringLiteral("SELECT local_path FROM media_items WHERE url_hash = :h LIMIT 1;"));
                    chk.bindValue(QStringLiteral(":h"), uHash);
                    if (chk.exec() && chk.next()) {
                        const QString existingRel = chk.textAt(0);
                        const QString existingFull = containedPath(existingRel);
                        if (!existingFull.isEmpty() && QFileInfo::exists(existingFull)) continue;
                    }

                    const QString dstRel = targetPathFor(kind, uHash, url, fileName);
                    const QString dstFull = containedPath(dstRel);
                    if (dstFull.isEmpty()) continue;
                    QDir().mkpath(QFileInfo(dstFull).absolutePath());
                    QFile::remove(dstFull);
                    if (!Fs::FileUtils::linkOrCopy(srcFile, dstFull)) continue;
                    QFile::setPermissions(dstFull, QFileDevice::ReadOwner | QFileDevice::WriteOwner);
                    const qint64 sz = QFileInfo(dstFull).size();
                    if (sz > 0 && insertMediaItem(uHash, url, msgId, cliId, convId, kind, dstRel, fileName, sz, msgTs)) {
                        removeQueueEntry(uHash);
                        ++merged;
                    }
                }
            }
            impDb.close();
        }
    }
    refreshStatsNow();
    return merged;
}

}

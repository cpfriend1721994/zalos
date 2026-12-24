#include "data_transfer.h"
#include "core/network/message_parser.h"
#include "network/background_job.h"
#include "platform/storage_manager.h"

#include "media_archive.h"
#include "offline_store.h"
#include "pc_backup.h"
#include "core/db/sqlite_db.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QMutexLocker>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QPointer>
#include <QScopeGuard>
#include <QSet>
#include "yyjson.h"
#include "core/platform/memory_tuning.h"
#include <QStorageInfo>
#include <QTemporaryDir>
#include <algorithm>
#include <QThreadPool>
#include <QThread>
#include <QUrl>
#include <QtEndian>

#include <openssl/evp.h>
#include <zlib.h>

#include <array>
#include <atomic>
#include <cstring>
#include <memory>

namespace Db = Zalos::Core::Db;

namespace Zalos::Core::Offline {

namespace {

constexpr char kMagic[8] = {'Z', 'B', 'A', 'K', 0, 1, 0, 0};
constexpr char kFooterMagic[4] = {'Z', 'E', 'N', 'D'};
constexpr quint32 kFormatVersion = 1;
constexpr qint64 kChunkBytes = 64 * 1024;

std::atomic<bool> s_english{false};

QString trText(const char* vi, const char* en) {
    return QString::fromUtf8(s_english.load() ? en : vi);
}

constexpr qint64 kSpaceMargin = qint64(256) << 20;

QString spaceShortfall(const QList<QPair<QString, qint64>>& needs) {
    QHash<QString, qint64> perVolume;
    QHash<QString, qint64> available;
    for (const auto& need : needs) {
        const QStorageInfo storage(need.first);
        if (!storage.isValid() || storage.bytesAvailable() < 0) continue;
        perVolume[storage.rootPath()] += need.second;
        available[storage.rootPath()] = storage.bytesAvailable();
    }
    qint64 missing = 0;
    for (auto it = perVolume.cbegin(); it != perVolume.cend(); ++it)
        missing = qMax(missing, it.value() + kSpaceMargin - available.value(it.key()));
    if (missing <= 0) return {};
    return trText("Không đủ dung lượng trống, cần thêm khoảng %1. Hãy giải phóng ổ đĩa rồi thử lại.",
                  "Not enough free space; about %1 more is needed. Free up disk space and try again.")
        .arg(QLocale().formattedDataSize(missing, 1, QLocale::DataSizeTraditionalFormat));
}

bool dropThreads(const QString& dbPath, const QSet<QString>& ids, const QStringList& statements) {
    if (ids.isEmpty() || dbPath.isEmpty() || !QFileInfo::exists(dbPath)) return true;
    bool ok = false;
    {
        Db::Database db = Db::Database::open(dbPath, Db::OpenMode::ReadWriteCreate);
        if (db.isOpen()) {
            Db::Query q(db);
            ok = q.exec(QStringLiteral("CREATE TEMP TABLE dropped (id TEXT PRIMARY KEY)"))
                && q.prepare(QStringLiteral("INSERT OR IGNORE INTO dropped VALUES (?)"));
            for (auto it = ids.cbegin(); ok && it != ids.cend(); ++it) {
                q.finish();
                q.addBindValue(*it);
                ok = q.exec();
            }
            for (const auto& sql : statements) ok = ok && q.exec(sql);
            ok = ok && q.exec(QStringLiteral("DROP TABLE dropped")) && q.exec(QStringLiteral("VACUUM"));
        }
        db.close();
    }
    return ok;
}

bool dropHiddenThreads(const QString& messagesDb, const QString& mediaIndex, const QSet<QString>& ids) {
    return dropThreads(messagesDb, ids, {
               QStringLiteral("DELETE FROM reaction_events WHERE msg_id IN (SELECT id FROM messages WHERE conv_id IN (SELECT id FROM dropped))"),
               QStringLiteral("DELETE FROM unread_reactions WHERE conv_id IN (SELECT id FROM dropped)"),
               QStringLiteral("DELETE FROM read_points WHERE conv_id IN (SELECT id FROM dropped)"),
               QStringLiteral("DELETE FROM message_tombstones WHERE conv_id IN (SELECT id FROM dropped)"),
               QStringLiteral("DELETE FROM messages WHERE conv_id IN (SELECT id FROM dropped)"),
               QStringLiteral("DELETE FROM conversations WHERE id IN (SELECT id FROM dropped)")})
        && dropThreads(mediaIndex, ids, {QStringLiteral("DELETE FROM media_items WHERE conv_id IN (SELECT id FROM dropped)")});
}

constexpr qreal kExtractShare = 0.6;

struct ExportItem {
    QString relPath;
    QString srcPath;
};

QByteArray u32be(quint32 v) {
    QByteArray out(4, Qt::Uninitialized);
    qToBigEndian(v, reinterpret_cast<uchar*>(out.data()));
    return out;
}

QByteArray u64be(quint64 v) {
    QByteArray out(8, Qt::Uninitialized);
    qToBigEndian(v, reinterpret_cast<uchar*>(out.data()));
    return out;
}

quint32 readU32be(const char* p) {
    return qFromBigEndian<quint32>(reinterpret_cast<const uchar*>(p));
}

quint64 readU64be(const char* p) {
    return qFromBigEndian<quint64>(reinterpret_cast<const uchar*>(p));
}

bool shouldCompressPath(const QString& relPath) {
    const QString lower = relPath.toLower();
    return lower == QLatin1String("offline.db")
        || lower == QLatin1String("media_index.db")
        || lower == QLatin1String("manifest.json")
        || lower.startsWith(QLatin1String("media/files/"));
}

bool isSafeRelativePath(const QString& rel) {
    if (rel.isEmpty() || rel.startsWith(QLatin1Char('/')) || rel.contains(QLatin1Char('\\'))) return false;
    const QStringList parts = rel.split(QLatin1Char('/'));
    for (const QString& seg : parts) {
        if (seg.isEmpty() || seg == QLatin1String(".") || seg == QLatin1String("..")) return false;
    }
    return true;
}

int collectMedia(const QVector<MediaArchive::MediaEntry>& entries, const QString& root, const QSet<QString>& hidden,
                 QVector<ExportItem>* items) {
    int count = 0;
    for (const auto& entry : entries) {
        const QString full = QFileInfo(entry.localPath).isAbsolute() ? entry.localPath : QDir(root).filePath(entry.localPath);
        if (hidden.contains(entry.convId) || !isSafeRelativePath(entry.localPath) || !QFileInfo::exists(full)) continue;
        items->append({QStringLiteral("media/") + entry.localPath, full});
        ++count;
    }
    return count;
}

struct StreamOut {
    bool ok{false};
    quint64 rawSize{0};
    quint64 payloadSize{0};
    QByteArray sha256;
    QString error;
};

StreamOut writeEntryStream(QFile& archive, const QString& relPath, QIODevice& src, bool compress,
                           const std::atomic<bool>& cancelled) {
    StreamOut res;
    const QByteArray nameBytes = relPath.toUtf8();
    if (nameBytes.isEmpty() || nameBytes.size() > 65535) {
        res.error = QStringLiteral("invalid entry name");
        return res;
    }

    const quint8 flags = compress ? 1 : 0;
    const qint64 headerPos = archive.pos();
    if (archive.write(u32be(quint32(nameBytes.size()))) != 4
        || archive.write(nameBytes) != nameBytes.size()
        || archive.write(reinterpret_cast<const char*>(&flags), 1) != 1) {
        res.error = QStringLiteral("write failed");
        return res;
    }
    const qint64 patchPos = archive.pos();
    const QByteArray zeros(8 + 8 + 32, '\0');
    if (archive.write(zeros) != zeros.size()) {
        res.error = QStringLiteral("write failed");
        return res;
    }

    EVP_MD_CTX* md = EVP_MD_CTX_new();
    if (!md || EVP_DigestInit_ex(md, EVP_sha256(), nullptr) != 1) {
        if (md) EVP_MD_CTX_free(md);
        res.error = QStringLiteral("hash init failed");
        return res;
    }

    z_stream zs{};
    bool zOpen = false;
    if (compress) {
        if (deflateInit(&zs, Z_DEFAULT_COMPRESSION) != Z_OK) {
            EVP_MD_CTX_free(md);
            res.error = QStringLiteral("compress init failed");
            return res;
        }
        zOpen = true;
    }

    auto cleanup = [&]() {
        if (zOpen) deflateEnd(&zs);
        EVP_MD_CTX_free(md);
    };

    QByteArray inBuf(kChunkBytes, Qt::Uninitialized);
    QByteArray outBuf(kChunkBytes, Qt::Uninitialized);

    while (!src.atEnd()) {
        if (cancelled.load()) {
            cleanup();
            res.error = QStringLiteral("cancelled");
            return res;
        }
        const qint64 n = src.read(inBuf.data(), inBuf.size());
        if (n < 0) {
            cleanup();
            res.error = QStringLiteral("read failed");
            return res;
        }
        if (n == 0) break;
        EVP_DigestUpdate(md, inBuf.constData(), size_t(n));
        res.rawSize += quint64(n);

        if (!compress) {
            if (archive.write(inBuf.constData(), n) != n) {
                cleanup();
                res.error = QStringLiteral("write failed");
                return res;
            }
            res.payloadSize += quint64(n);
        } else {
            zs.next_in = reinterpret_cast<Bytef*>(inBuf.data());
            zs.avail_in = uInt(n);
            while (zs.avail_in > 0) {
                zs.next_out = reinterpret_cast<Bytef*>(outBuf.data());
                zs.avail_out = uInt(outBuf.size());
                if (deflate(&zs, Z_NO_FLUSH) == Z_STREAM_ERROR) {
                    cleanup();
                    res.error = QStringLiteral("compress failed");
                    return res;
                }
                const qint64 produced = outBuf.size() - qint64(zs.avail_out);
                if (produced > 0) {
                    if (archive.write(outBuf.constData(), produced) != produced) {
                        cleanup();
                        res.error = QStringLiteral("write failed");
                        return res;
                    }
                    res.payloadSize += quint64(produced);
                }
            }
        }
    }

    if (compress) {
        zs.next_in = nullptr;
        zs.avail_in = 0;
        int ret = Z_OK;
        do {
            zs.next_out = reinterpret_cast<Bytef*>(outBuf.data());
            zs.avail_out = uInt(outBuf.size());
            ret = deflate(&zs, Z_FINISH);
            if (ret == Z_STREAM_ERROR) {
                cleanup();
                res.error = QStringLiteral("compress finish failed");
                return res;
            }
            const qint64 produced = outBuf.size() - qint64(zs.avail_out);
            if (produced > 0) {
                if (archive.write(outBuf.constData(), produced) != produced) {
                    cleanup();
                    res.error = QStringLiteral("write failed");
                    return res;
                }
                res.payloadSize += quint64(produced);
            }
        } while (ret != Z_STREAM_END);
    }

    unsigned char digest[32]{};
    unsigned int dLen = 0;
    EVP_DigestFinal_ex(md, digest, &dLen);
    res.sha256 = QByteArray(reinterpret_cast<const char*>(digest), 32);
    cleanup();

    const qint64 endPos = archive.pos();
    if (!archive.seek(patchPos)
        || archive.write(u64be(res.rawSize)) != 8
        || archive.write(u64be(res.payloadSize)) != 8
        || archive.write(res.sha256) != 32
        || !archive.seek(endPos)) {
        Q_UNUSED(headerPos);
        res.error = QStringLiteral("seek failed");
        return res;
    }
    res.ok = true;
    return res;
}

struct ReadEntryResult {
    bool ok{false};
    QString path;
    quint8 flags{0};
    quint64 rawSize{0};
    quint64 payloadSize{0};
    QByteArray expectedSha;
    QByteArray actualSha;
    QString error;
};

ReadEntryResult readEntryToDevice(QFile& archive, QIODevice* outDevice, qint64 maxBytesLimit,
                                    const std::atomic<bool>& cancelled) {
    ReadEntryResult res;
    QByteArray lenBuf = archive.read(4);
    if (lenBuf.size() != 4) {
        res.error = QStringLiteral("truncated entry header");
        return res;
    }
    const quint32 nameLen = readU32be(lenBuf.constData());
    if (nameLen == 0 || nameLen > 65535) {
        res.error = QStringLiteral("invalid entry name length");
        return res;
    }
    const QByteArray nameBytes = archive.read(nameLen);
    if (nameBytes.size() != qint64(nameLen)) {
        res.error = QStringLiteral("truncated entry name");
        return res;
    }
    res.path = QString::fromUtf8(nameBytes);
    QByteArray meta = archive.read(1 + 8 + 8 + 32);
    if (meta.size() != 1 + 8 + 8 + 32) {
        res.error = QStringLiteral("truncated entry metadata");
        return res;
    }
    res.flags = quint8(meta.at(0));
    res.rawSize = readU64be(meta.constData() + 1);
    res.payloadSize = readU64be(meta.constData() + 9);
    res.expectedSha = meta.mid(17, 32);

    if (maxBytesLimit > 0 && res.rawSize > quint64(maxBytesLimit)) {
        res.error = QStringLiteral("entry exceeds maximum allowed size");
        return res;
    }

    EVP_MD_CTX* md = EVP_MD_CTX_new();
    if (!md || EVP_DigestInit_ex(md, EVP_sha256(), nullptr) != 1) {
        if (md) EVP_MD_CTX_free(md);
        res.error = QStringLiteral("hash init failed");
        return res;
    }

    const bool compressed = (res.flags == 1);
    z_stream zs{};
    bool zOpen = false;
    if (compressed) {
        if (inflateInit(&zs) != Z_OK) {
            EVP_MD_CTX_free(md);
            res.error = QStringLiteral("decompress init failed");
            return res;
        }
        zOpen = true;
    }
    auto cleanup = [&]() {
        if (zOpen) inflateEnd(&zs);
        EVP_MD_CTX_free(md);
    };

    quint64 remaining = res.payloadSize;
    quint64 writtenRaw = 0;
    QByteArray inBuf(kChunkBytes, Qt::Uninitialized);
    QByteArray outBuf(kChunkBytes, Qt::Uninitialized);
    bool streamEnded = !compressed;

    while (remaining > 0) {
        if (cancelled.load()) {
            cleanup();
            res.error = QStringLiteral("cancelled");
            return res;
        }
        const qint64 toRead = qint64(qMin<quint64>(remaining, quint64(inBuf.size())));
        const qint64 n = archive.read(inBuf.data(), toRead);
        if (n <= 0) {
            cleanup();
            res.error = QStringLiteral("unexpected end of archive");
            return res;
        }
        remaining -= quint64(n);

        if (!compressed) {
            writtenRaw += quint64(n);
            if (writtenRaw > res.rawSize) {
                cleanup();
                res.error = QStringLiteral("size mismatch");
                return res;
            }
            EVP_DigestUpdate(md, inBuf.constData(), size_t(n));
            if (outDevice && outDevice->write(inBuf.constData(), n) != n) {
                cleanup();
                res.error = QStringLiteral("write failed");
                return res;
            }
        } else {
            zs.next_in = reinterpret_cast<Bytef*>(inBuf.data());
            zs.avail_in = uInt(n);
            while (zs.avail_in > 0) {
                zs.next_out = reinterpret_cast<Bytef*>(outBuf.data());
                zs.avail_out = uInt(outBuf.size());
                const int ret = inflate(&zs, Z_NO_FLUSH);
                if (ret == Z_STREAM_ERROR || ret == Z_DATA_ERROR || ret == Z_MEM_ERROR || ret == Z_NEED_DICT) {
                    cleanup();
                    res.error = QStringLiteral("corrupt compressed stream");
                    return res;
                }
                const qint64 produced = outBuf.size() - qint64(zs.avail_out);
                if (produced > 0) {
                    writtenRaw += quint64(produced);
                    if (writtenRaw > res.rawSize) {
                        cleanup();
                        res.error = QStringLiteral("decompressed size overflow");
                        return res;
                    }
                    EVP_DigestUpdate(md, outBuf.constData(), size_t(produced));
                    if (outDevice && outDevice->write(outBuf.constData(), produced) != produced) {
                        cleanup();
                        res.error = QStringLiteral("write failed");
                        return res;
                    }
                }
                if (ret == Z_STREAM_END) {
                    streamEnded = true;
                    break;
                }
            }
        }
    }

    if (!streamEnded || writtenRaw != res.rawSize) {
        cleanup();
        res.error = QStringLiteral("incomplete entry payload");
        return res;
    }

    unsigned char digest[32]{};
    unsigned int dLen = 0;
    EVP_DigestFinal_ex(md, digest, &dLen);
    res.actualSha = QByteArray(reinterpret_cast<const char*>(digest), 32);
    cleanup();

    if (res.actualSha != res.expectedSha) {
        res.error = QStringLiteral("checksum mismatch");
        return res;
    }
    res.ok = true;
    return res;
}

}

DataTransfer::DataTransfer(ZaloOfflineStore* offlineStore, MediaArchive* mediaArchive, QObject* parent)
    : QObject(parent), m_offlineStore(offlineStore), m_mediaArchive(mediaArchive) {}

DataTransfer::~DataTransfer() {
    m_cancelled->store(true);
}

QString DataTransfer::normalizeLocalPath(const QString& pathOrUrl) {
    if (pathOrUrl.isEmpty()) return {};
    const QUrl u(pathOrUrl);
    if (u.isLocalFile()) return u.toLocalFile();
    return pathOrUrl;
}

QString DataTransfer::currentAccountHash() const {
    if (m_mediaArchive && !m_mediaArchive->accountHash().isEmpty()) return m_mediaArchive->accountHash();
    if (m_offlineStore && !m_offlineStore->ownerUid().isEmpty()) {
        return MediaArchive::accountHashOf(m_offlineStore->ownerUid());
    }
    return {};
}

void DataTransfer::setProgressValue(qreal value) {
    const qreal clamped = qBound(0.0, value, 1.0);
    if (qAbs(m_progress - clamped) < 0.005) return;
    m_progress = clamped;
    emit progressChanged();
}

void DataTransfer::setLanguage(const QString& language) {
    s_english.store(language == QLatin1String("en"));
}

void DataTransfer::finishState(const QString& status) {
    m_busy = false;
    m_exporting = false;
    m_statusText = status;
    emit stateChanged();
}

void DataTransfer::resolvePcKey(const QString& owner, bool exporting, std::function<void(PcBackup::KeyPtr, QString)> done) {
    const auto unavailable = trText("Không lấy được mã khóa Zalo PC. Kiểm tra kết nối và phiên đăng nhập rồi thử lại.",
                                    "Couldn't get the Zalo PC key. Check your connection and sign-in session, then retry.");
    if (!m_pcKeyProvider) {
        done({}, unavailable);
        return;
    }
    m_cancelled->store(false);
    m_busy = true;
    m_exporting = exporting;
    m_progress = 0;
    m_statusText = trText("Đang lấy mã khóa sao lưu Zalo PC…", "Getting your Zalo PC backup key…");
    emit stateChanged();
    emit progressChanged();
    QPointer<DataTransfer> self(this);
    m_pcKeyProvider(owner, [self, owner, unavailable, done = std::move(done)](PcBackup::KeyPtr key) {
        if (!self) return;
        if (self->m_cancelled->load() || !self->m_offlineStore || self->m_offlineStore->ownerUid() != owner) {
            done({}, trText("Đã hủy thao tác hoặc tài khoản đã thay đổi.", "Operation cancelled or account changed."));
        } else {
            const auto error = key ? QString() : unavailable;
            done(std::move(key), error);
        }
    });
}

void DataTransfer::refreshEstimateAsync() {
    struct Reading {
        ZaloOfflineStore::ExportSummary messages;
        MediaArchive::Stats media;
    };
    const quint64 seq = ++m_estimateSeq;
    const quint64 statsSeq = m_mediaArchive ? m_mediaArchive->beginStatsRead() : 0;
    const QString dbPath = m_offlineStore ? m_offlineStore->databasePath() : QString();
    const QString indexPath = m_mediaArchive ? m_mediaArchive->indexDatabasePath() : QString();
    Network::runInBackground<Reading>(
        this,
        [dbPath, indexPath]() {
            return Reading{ZaloOfflineStore::exportSummaryAt(dbPath), MediaArchive::statsAt(indexPath)};
        },
        [this, seq, statsSeq](const Reading& reading) {
            if (m_mediaArchive) m_mediaArchive->applyStatsRead(statsSeq, reading.media);
            if (seq == m_estimateSeq) applyEstimate(reading.messages, reading.media.kinds);
        });
}

void DataTransfer::applyEstimate(const ZaloOfflineStore::ExportSummary& dbSum, const QVariantMap& kStats) {
    QVariantMap next;

    auto kindBytes = [&](const QString& k) {
        return kStats.value(k).toMap().value(QStringLiteral("bytes")).toLongLong();
    };
    auto kindCount = [&](const QString& k) {
        return kStats.value(k).toMap().value(QStringLiteral("count")).toInt();
    };

    next.insert(QStringLiteral("messagesBytes"), dbSum.dbBytes);
    next.insert(QStringLiteral("messagesCount"), dbSum.messageCount);
    next.insert(QStringLiteral("conversationsCount"), dbSum.conversationCount);
    next.insert(QStringLiteral("photosBytes"), kindBytes(QStringLiteral("photos")));
    next.insert(QStringLiteral("photosCount"), kindCount(QStringLiteral("photos")));
    next.insert(QStringLiteral("videosBytes"), kindBytes(QStringLiteral("videos")));
    next.insert(QStringLiteral("videosCount"), kindCount(QStringLiteral("videos")));
    next.insert(QStringLiteral("filesBytes"), kindBytes(QStringLiteral("files")));
    next.insert(QStringLiteral("filesCount"), kindCount(QStringLiteral("files")));
    next.insert(QStringLiteral("voiceBytes"), kindBytes(QStringLiteral("voice")));
    next.insert(QStringLiteral("voiceCount"), kindCount(QStringLiteral("voice")));

    if (m_estimate != next) {
        m_estimate = next;
        ++m_estimateRevision;
        emit estimateChanged();
    }
}

qint64 DataTransfer::estimatedBytes(bool includeMessages, bool includePhotos, bool includeVideos,
                                    bool includeFiles, bool includeVoice) const {
    qint64 sum = 0;
    if (includeMessages) sum += m_estimate.value(QStringLiteral("messagesBytes")).toLongLong();
    if (includePhotos) sum += m_estimate.value(QStringLiteral("photosBytes")).toLongLong();
    if (includeVideos) sum += m_estimate.value(QStringLiteral("videosBytes")).toLongLong();
    if (includeFiles) sum += m_estimate.value(QStringLiteral("filesBytes")).toLongLong();
    if (includeVoice) sum += m_estimate.value(QStringLiteral("voiceBytes")).toLongLong();
    return sum;
}

void DataTransfer::startPcBackupExport(const QString& destPath, bool includeMessages, bool includePhotos,
                                       bool includeVideos, bool includeFiles, bool includeVoice) {
    if (m_busy) return;
    const auto path = normalizeLocalPath(destPath);
    if (!path.endsWith(QLatin1String(".zl.zip"), Qt::CaseInsensitive)) {
        const auto error = trText("Chọn tên tệp kết thúc bằng .zl.zip.", "Choose a filename ending in .zl.zip.");
        finishState(error);
        emit exportFinished(false, path, error);
        return;
    }
    startExport(destPath, includeMessages, includePhotos, includeVideos, includeFiles, includeVoice);
}

void DataTransfer::startExport(const QString& destPath, bool includeMessages, bool includePhotos,
                               bool includeVideos, bool includeFiles, bool includeVoice) {
    if (m_busy) return;
    QString resolved = normalizeLocalPath(destPath).trimmed();
    if (resolved.isEmpty()) return;
    if (resolved.endsWith(QLatin1String(".zl.zip"), Qt::CaseInsensitive)) {
        const auto owner = m_offlineStore ? m_offlineStore->ownerUid() : QString();
        if (owner.isEmpty()) {
            emit exportFinished(false, resolved, trText("Hãy đăng nhập trước khi xuất dữ liệu.", "Please sign in before exporting."));
            return;
        }
        const qint64 messagesBytes = m_estimate.value(QStringLiteral("messagesBytes")).toLongLong();
        const QString shortfall = spaceShortfall({
            {Platform::StorageManager::privateTempDir(), messagesBytes},
            {QFileInfo(resolved).absolutePath(), estimatedBytes(includeMessages, includePhotos, includeVideos, includeFiles, includeVoice)}});
        if (!shortfall.isEmpty()) {
            finishState(shortfall);
            emit exportFinished(false, resolved, shortfall);
            return;
        }
        resolvePcKey(owner, true, [this, resolved, includeMessages, includePhotos, includeVideos, includeFiles, includeVoice]
                     (PcBackup::KeyPtr key, const QString& error) {
            if (!key) {
                finishState(error);
                emit exportFinished(false, resolved, error);
                return;
            }
            startPcExport(resolved, includeMessages, includePhotos, includeVideos, includeFiles, includeVoice, std::move(key));
        });
        return;
    }
    if (!resolved.endsWith(QLatin1String(".zbak"), Qt::CaseInsensitive)) resolved += QStringLiteral(".zbak");

    const QString accHash = currentAccountHash();
    if (accHash.isEmpty()) {
        emit exportFinished(false, resolved,
                            trText("Chưa có tài khoản đang hoạt động để xuất dữ liệu.",
                                   "No active account to export data."));
        return;
    }

    const Source source = currentSource();
    const bool withMessages = includeMessages && !source.storePath.isEmpty() && m_offlineStore->flushBatch();
    QSet<QString> kinds;
    if (includePhotos) kinds.insert(QStringLiteral("photos"));
    if (includeVideos) kinds.insert(QStringLiteral("videos"));
    if (includeFiles) kinds.insert(QStringLiteral("files"));
    if (includeVoice) kinds.insert(QStringLiteral("voice"));
    const QSet<QString> hidden = m_hiddenThreads ? m_hiddenThreads() : QSet<QString>();
    beginState(true, trText("Đang xuất dữ liệu…", "Exporting data…"));

    const QString appVer = m_appVersion;
    const auto cancelFlag = m_cancelled;
    QPointer<DataTransfer> self(this);

    QThreadPool::globalInstance()->start(
        [self, cancelFlag, source, withMessages, includeMessages, kinds, resolved, accHash, appVer, hidden]() {
        const Zalos::Core::Platform::ThreadHeapRelease heapRelease;
        const auto finish = [&self, &resolved](bool ok, const QString& message) {
            if (QObject* app = QCoreApplication::instance()) {
                QMetaObject::invokeMethod(app, [self, resolved, ok, message]() {
                    if (self) self->finishExport(ok, resolved, message);
                }, Qt::QueuedConnection);
            }
        };
        QTemporaryDir tempDir(Platform::StorageManager::privateTempDir() + QStringLiteral("/zbak-XXXXXX"));
        const QString snapDb = tempDir.filePath(QStringLiteral("offline.db"));
        const QString snapIdx = tempDir.filePath(QStringLiteral("media_index.db"));
        if (!tempDir.isValid()) {
            finish(false, trText("Không tạo được thư mục tạm để xuất dữ liệu.",
                                 "Couldn't create temporary directory for export."));
            return;
        }
        QVector<ExportItem> items;
        ZaloOfflineStore::ExportSummary summary;
        if (withMessages) {
            if (!ZaloOfflineStore::snapshotAt(source.storePath, snapDb, source.owner)) {
                finish(false, trText("Không chụp được cơ sở dữ liệu tin nhắn.", "Couldn't snapshot the message database."));
                return;
            }
            items.append({QStringLiteral("offline.db"), snapDb});
        } else if (includeMessages && !source.storePath.isEmpty()) {
            finish(false, trText("Không chụp được cơ sở dữ liệu tin nhắn.", "Couldn't snapshot the message database."));
            return;
        }
        int mediaCount = 0;
        if (!kinds.isEmpty()) {
            if (const auto archive = MediaArchive::openWorker(source.mediaDir)) {
                if (archive->snapshotIndexTo(snapIdx)) items.append({QStringLiteral("media_index.db"), snapIdx});
                mediaCount = collectMedia(archive->listEntries(kinds), source.mediaDir, hidden, &items);
            }
        }
        if (items.isEmpty()) {
            finish(false, trText("Không có dữ liệu phù hợp để xuất.", "There is no selected data to export."));
            return;
        }
        if (!dropHiddenThreads(snapDb, snapIdx, hidden)) {
            finish(false, trText("Không chuẩn bị được dữ liệu để xuất.", "Couldn't prepare the data for export."));
            return;
        }
        if (withMessages) summary = ZaloOfflineStore::exportSummaryAt(snapDb);
        const auto report = progressReporter(self, 0.0, 1.0);

        const QString partPath = resolved + QStringLiteral(".part");
        QDir().mkpath(QFileInfo(resolved).absolutePath());
        QFile::remove(partPath);

        QString failMsg;
        bool ok = false;

        QFile out(partPath);
        if (!out.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            failMsg = trText("Không mở được tệp đích để ghi.", "Couldn't open destination file for writing.");
        } else {
            QFile::setPermissions(partPath, QFileDevice::ReadOwner | QFileDevice::WriteOwner);
            if (out.write(kMagic, sizeof(kMagic)) != sizeof(kMagic)) {
                failMsg = trText("Không ghi được tiêu đề tệp sao lưu.", "Couldn't write backup header.");
            } else {
                QJsonArray manifestEntries;
                qint64 totalBytes = 0;
                bool failed = false;

                for (int i = 0; i < items.size(); ++i) {
                    if (cancelFlag->load()) {
                        failMsg = trText("Đã hủy xuất dữ liệu.", "Export cancelled.");
                        failed = true;
                        break;
                    }
                    const auto& item = items.at(i);
                    QFile src(item.srcPath);
                    if (!src.open(QIODevice::ReadOnly)) {
                        failMsg = trText("Không đọc được dữ liệu nguồn khi xuất.", "Couldn't read source data during export.");
                        failed = true;
                        break;
                    }
                    const StreamOut sr = writeEntryStream(out, item.relPath, src, shouldCompressPath(item.relPath),
                                                          *cancelFlag);
                    if (!sr.ok) {
                        failMsg = sr.error == QLatin1String("cancelled")
                                      ? trText("Đã hủy xuất dữ liệu.", "Export cancelled.")
                                      : trText("Lỗi ghi tệp sao lưu: ", "Backup write error: ") + sr.error;
                        failed = true;
                        break;
                    }
                    totalBytes += qint64(sr.rawSize);
                    manifestEntries.append(QJsonObject{
                        {QStringLiteral("path"), item.relPath},
                        {QStringLiteral("size"), qint64(sr.rawSize)},
                        {QStringLiteral("sha256"), QString::fromLatin1(sr.sha256.toHex())}
                    });
                    report(qreal(i + 1) / qreal(items.size() + 1));
                }

                if (!failed) {
                    QJsonObject manifestObj{
                        {QStringLiteral("formatVersion"), int(kFormatVersion)},
                        {QStringLiteral("appVersion"), appVer},
                        {QStringLiteral("accountHash"), accHash},
                        {QStringLiteral("exportedAt"), QDateTime::currentMSecsSinceEpoch()},
                        {QStringLiteral("messageCount"), summary.messageCount},
                        {QStringLiteral("conversationCount"), summary.conversationCount},
                        {QStringLiteral("mediaCount"), mediaCount},
                        {QStringLiteral("totalBytes"), totalBytes},
                        {QStringLiteral("entries"), manifestEntries}
                    };
                    const QByteArray manifestBytes = QJsonDocument(manifestObj).toJson(QJsonDocument::Compact);
                    QFileDevice::FileError fErr = QFileDevice::NoError;
                    Q_UNUSED(fErr);
                    const qint64 manifestOffset = out.pos();
                    class MemoryDevice : public QIODevice {
                    public:
                        explicit MemoryDevice(const QByteArray& d) : m_data(d) { open(QIODevice::ReadOnly); }
                        bool atEnd() const override { return m_pos >= m_data.size(); }
                        qint64 readData(char* dst, qint64 maxLen) override {
                            const qint64 n = qMin<qint64>(maxLen, m_data.size() - m_pos);
                            if (n > 0) std::memcpy(dst, m_data.constData() + m_pos, size_t(n));
                            m_pos += n;
                            return n;
                        }
                        qint64 writeData(const char*, qint64) override { return -1; }
                    private:
                        QByteArray m_data;
                        qint64 m_pos{0};
                    } manifestDev(manifestBytes);

                    const StreamOut mr = writeEntryStream(out, QStringLiteral("manifest.json"), manifestDev, true,
                                                          *cancelFlag);
                    if (!mr.ok) {
                        failMsg = trText("Không ghi được bảng mô tả sao lưu.", "Couldn't write backup manifest.");
                    } else if (out.write(u64be(quint64(manifestOffset))) != 8
                               || out.write(u32be(kFormatVersion)) != 4
                               || out.write(kFooterMagic, 4) != 4
                               || !out.flush()) {
                        failMsg = trText("Không hoàn tất được tệp sao lưu.", "Couldn't finalize backup file.");
                    } else {
                        ok = true;
                    }
                }
            }
            out.close();
        }

        if (ok) {
            QFile::remove(resolved);
            if (!QFile::rename(partPath, resolved)) {
                ok = false;
                failMsg = trText("Không lưu được tệp sao lưu vào đích đã chọn.", "Couldn't move backup to target path.");
            }
        }
        if (!ok) QFile::remove(partPath);

        finish(ok, ok ? trText("Đã xuất dữ liệu thành công.", "Export completed successfully.") : failMsg);
    });
}

void DataTransfer::startImport(const QString& srcPath) {
    if (m_busy) return;
    const QString resolved = normalizeLocalPath(srcPath).trimmed();
    if (resolved.isEmpty() || !QFileInfo::exists(resolved)) {
        emit importFinished(false, 0, 0,
                            trText("Không tìm thấy tệp sao lưu đã chọn.", "Selected backup file was not found."));
        return;
    }

    const QString accHash = currentAccountHash();
    if (accHash.isEmpty()) {
        emit importFinished(false, 0, 0,
                            trText("Hãy đăng nhập trước khi nhập dữ liệu.", "Please sign in before importing data."));
        return;
    }

    const bool pc = resolved.endsWith(QLatin1String(".zl.zip"), Qt::CaseInsensitive);
    if (pc) {
        const auto owner = m_offlineStore ? m_offlineStore->ownerUid() : QString();
        if (owner.isEmpty()) {
            emit importFinished(false, 0, 0, trText("Hãy đăng nhập trước khi nhập dữ liệu.", "Please sign in before importing data."));
            return;
        }
        const QString shortfall = spaceShortfall({{Platform::StorageManager::privateTempDir(), 2 * QFileInfo(resolved).size()}});
        if (!shortfall.isEmpty()) {
            finishState(shortfall);
            emit importFinished(false, 0, 0, shortfall);
            return;
        }
        resolvePcKey(owner, false, [this, resolved, accHash](PcBackup::KeyPtr key, const QString& error) {
            if (!key) {
                finishState(error);
                emit importFinished(false, 0, 0, error);
                return;
            }
            importArchive(resolved, accHash, std::move(key));
        });
    } else {
        importArchive(resolved, accHash, {});
    }
}

void DataTransfer::importArchive(const QString& resolved, const QString& accHash, PcBackup::KeyPtr pcKey) {
    auto tempDir = std::make_shared<QTemporaryDir>(Platform::StorageManager::privateTempDir() + QStringLiteral("/zbak-XXXXXX"));
    if (!tempDir->isValid()) {
        const auto error = trText("Không tạo được thư mục tạm để giải nén.", "Couldn't create temporary folder for import.");
        finishState(error);
        emit importFinished(false, 0, 0, error);
        return;
    }

    beginState(false, trText("Đang kiểm tra và nhập dữ liệu…", "Verifying and importing backup…"));

    const auto cancelFlag = m_cancelled;
    const auto applying = m_applying;
    const Source target = currentSource();
    const QString owner = target.owner;
    QPointer<DataTransfer> self(this);
    QThreadPool::globalInstance()->start([self, cancelFlag, applying, target, tempDir, resolved, accHash, owner, pcKey = std::move(pcKey)]() mutable {
        const Zalos::Core::Platform::ThreadHeapRelease heapRelease;
        const auto report = progressReporter(self, 0.0, 1.0);
        const bool pc = bool(pcKey);
        bool ok = false;
        QString failMsg;

        if (pcKey) {
            ok = PcBackup::unpack(resolved, tempDir->path(), owner, std::move(pcKey), *cancelFlag, &failMsg);
            ok = ok && PcBackup::stageImport(tempDir->path(), owner, *cancelFlag, &failMsg, s_english.load());
            if (!ok) failMsg = trText("Không nhập được bản sao lưu Zalo PC. Kiểm tra tệp, tài khoản và mã khóa rồi thử lại.",
                                      "Cannot import Zalo PC backup. Check the file, account and PC key, then try again.");
        } else {
        QFile in(resolved);
        if (!in.open(QIODevice::ReadOnly)) {
            failMsg = trText("Không mở được tệp sao lưu.", "Couldn't open backup file.");
        } else {
            const qint64 fSize = in.size();
            const QByteArray head = in.read(sizeof(kMagic));
            if (fSize < qint64(sizeof(kMagic) + 16) || head.size() != sizeof(kMagic)
                || std::memcmp(head.constData(), kMagic, sizeof(kMagic)) != 0) {
                failMsg = trText("Tệp này không phải định dạng sao lưu hợp lệ của Zalos.",
                                 "This file is not a valid Zalos backup.");
            } else if (!in.seek(fSize - 16)) {
                failMsg = trText("Không đọc được phần cuối tệp sao lưu.", "Couldn't read backup footer.");
            } else {
                const QByteArray footer = in.read(16);
                const quint64 manifestOffset = readU64be(footer.constData());
                const quint32 footerVer = readU32be(footer.constData() + 8);
                if (footer.size() != 16 || std::memcmp(footer.constData() + 12, kFooterMagic, 4) != 0
                    || footerVer != kFormatVersion || manifestOffset < sizeof(kMagic)
                    || qint64(manifestOffset) >= fSize - 16) {
                    failMsg = trText("Tệp sao lưu bị hỏng hoặc không đúng phiên bản.",
                                     "The backup file is corrupted or unsupported.");
                } else {
                    const QString manifestPath = tempDir->filePath(QStringLiteral("manifest.json"));
                    QFile manifestFile(manifestPath);
                    if (!manifestFile.open(QIODevice::ReadWrite | QIODevice::Truncate)
                        || !in.seek(qint64(manifestOffset))) {
                        failMsg = trText("Không đọc được bảng mô tả sao lưu.", "Couldn't read backup manifest.");
                    } else {
                        const ReadEntryResult mr = readEntryToDevice(
                            in, &manifestFile, 32 * 1024 * 1024, *cancelFlag);
                        manifestFile.seek(0);
                        const QByteArray manifestRaw = manifestFile.readAll();
                        manifestFile.close();
                        yyjson_doc* mDoc = yyjson_read(manifestRaw.constData(), size_t(manifestRaw.size()), 0);
                        const auto mDocGuard = qScopeGuard([&] { yyjson_doc_free(mDoc); });
                        yyjson_val* mRoot = mDoc ? yyjson_doc_get_root(mDoc) : nullptr;
                        yyjson_val* fvVal = yyjson_is_obj(mRoot) ? yyjson_obj_get(mRoot, "formatVersion") : nullptr;
                        const int fmtVer = yyjson_is_int(fvVal) ? int(yyjson_get_sint(fvVal))
                            : (yyjson_is_real(fvVal) ? int(yyjson_get_real(fvVal)) : 0);
                        yyjson_val* accVal = yyjson_is_obj(mRoot) ? yyjson_obj_get(mRoot, "accountHash") : nullptr;
                        const QString manifestAccHash = yyjson_is_str(accVal)
                            ? QString::fromUtf8(yyjson_get_str(accVal), qsizetype(yyjson_get_len(accVal)))
                            : QString();
                        if (!mr.ok || mr.path != QLatin1String("manifest.json") || !yyjson_is_obj(mRoot)
                            || fmtVer != int(kFormatVersion)) {
                            failMsg = trText("Tệp sao lưu bị hỏng (sai kiểm tra toàn vẹn).",
                                             "Backup verification failed.");
                        } else if (manifestAccHash != accHash) {
                            failMsg = trText("Bản sao lưu này thuộc tài khoản Zalo khác.",
                                             "This backup belongs to a different Zalo account.");
                        } else {
                            QHash<QString, std::pair<qint64, QByteArray>> expectedEntries;
                            yyjson_val* arr = yyjson_obj_get(mRoot, "entries");
                            if (yyjson_is_arr(arr)) {
                                yyjson_arr_iter it = yyjson_arr_iter_with(arr);
                                while (yyjson_val* eo = yyjson_arr_iter_next(&it)) {
                                    if (!yyjson_is_obj(eo)) continue;
                                    yyjson_val* pathVal = yyjson_obj_get(eo, "path");
                                    yyjson_val* sizeVal = yyjson_obj_get(eo, "size");
                                    yyjson_val* shaVal = yyjson_obj_get(eo, "sha256");
                                    const QString p = yyjson_is_str(pathVal)
                                        ? QString::fromUtf8(yyjson_get_str(pathVal), qsizetype(yyjson_get_len(pathVal)))
                                        : QString();
                                    qint64 sz = 0;
                                    if (yyjson_is_sint(sizeVal)) sz = yyjson_get_sint(sizeVal);
                                    else if (yyjson_is_uint(sizeVal)) sz = qint64(yyjson_get_uint(sizeVal));
                                    else if (yyjson_is_real(sizeVal)) sz = qint64(yyjson_get_real(sizeVal));
                                    else if (yyjson_is_str(sizeVal)) {
                                        sz = QByteArray::fromRawData(yyjson_get_str(sizeVal),
                                                                     qsizetype(yyjson_get_len(sizeVal))).toLongLong();
                                    }
                                    const QByteArray sha = yyjson_is_str(shaVal)
                                        ? QByteArray::fromHex(QByteArray::fromRawData(yyjson_get_str(shaVal),
                                                                                      qsizetype(yyjson_get_len(shaVal))))
                                        : QByteArray();
                                    expectedEntries.insert(p, {sz, sha});
                                }
                            }
                            if (!in.seek(sizeof(kMagic))) {
                                failMsg = trText("Không đọc lại được đầu tệp sao lưu.", "Couldn't rewind backup file.");
                            } else {
                                int extractedCount = 0;
                                bool failed = false;
                                const qint64 extractBudget = std::min<qint64>(qint64(32) << 30,
                                                                              std::max<qint64>(qint64(512) << 20, fSize * 8));
                                qint64 extractedBytes = 0;
                                while (in.pos() < qint64(manifestOffset)) {
                                    if (cancelFlag->load()) {
                                        failMsg = trText("Đã hủy nhập dữ liệu.", "Import cancelled.");
                                        failed = true;
                                        break;
                                    }
                                    QByteArray peekLen = in.read(4);
                                    if (peekLen.size() != 4) {
                                        failMsg = trText("Tệp sao lưu bị cắt cụt.", "Backup file is truncated.");
                                        failed = true;
                                        break;
                                    }
                                    const quint32 nLen = readU32be(peekLen.constData());
                                    if (nLen == 0 || nLen > 65535) {
                                        failMsg = trText("Tệp sao lưu chứa đường dẫn không hợp lệ.",
                                                         "Backup contains an unsafe path.");
                                        failed = true;
                                        break;
                                    }
                                    const QString entryPath = QString::fromUtf8(in.read(nLen));
                                    in.seek(in.pos() - 4 - qint64(nLen));
                                    if (!isSafeRelativePath(entryPath)) {
                                        failMsg = trText("Tệp sao lưu chứa đường dẫn không hợp lệ.",
                                                         "Backup contains an unsafe path.");
                                        failed = true;
                                        break;
                                    }
                                    const QString dst = tempDir->filePath(entryPath);
                                    QDir().mkpath(QFileInfo(dst).absolutePath());
                                    QFile outFile(dst);
                                    if (!outFile.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
                                        failMsg = trText("Không ghi được tệp giải nén tạm.",
                                                         "Couldn't write extracted file.");
                                        failed = true;
                                        break;
                                    }
                                    const ReadEntryResult er = readEntryToDevice(
                                        in, &outFile, std::max<qint64>(1, extractBudget - extractedBytes), *cancelFlag);
                                    outFile.close();
                                    extractedBytes += qint64(er.rawSize);
                                    if (!er.ok || !expectedEntries.contains(er.path)
                                        || qint64(er.rawSize) != expectedEntries.value(er.path).first
                                        || er.actualSha != expectedEntries.value(er.path).second) {
                                        QFile::remove(dst);
                                        failMsg = er.error == QLatin1String("cancelled")
                                                      ? trText("Đã hủy nhập dữ liệu.", "Import cancelled.")
                                                      : trText("Kiểm tra toàn vẹn tệp sao lưu thất bại.",
                                                               "Backup checksum verification failed.");
                                        failed = true;
                                        break;
                                    }
                                    ++extractedCount;
                                    if (!expectedEntries.isEmpty())
                                        report(kExtractShare * qreal(extractedCount) / qreal(expectedEntries.size()));
                                }
                                if (!failed && extractedCount != expectedEntries.size()) {
                                    failMsg = trText("Bản sao lưu thiếu tệp dữ liệu.", "Backup is missing expected entries.");
                                } else if (!failed) {
                                    ok = true;
                                }
                            }
                        }
                    }
                }
            }
            in.close();
        }
        }

        ImportOutcome outcome;
        if (ok) {
            const QMutexLocker locker(applying.get());
            outcome = applyImport(target, tempDir->path(), pc, *cancelFlag, progressReporter(self, kExtractShare, 1.0 - kExtractShare));
        } else {
            outcome.cancelled = cancelFlag->load();
            outcome.error = failMsg;
        }
        tempDir.reset();
        if (QObject* app = QCoreApplication::instance()) {
            QMetaObject::invokeMethod(app, [self, outcome, owner]() {
                if (self) self->finishImport(outcome, owner);
            }, Qt::QueuedConnection);
        }
    });
}

namespace {

QString snapshotParseVersion(const QString& path) {
    Db::Database db = Db::Database::open(path, Db::OpenMode::ReadOnly);
    if (!db.isOpen()) return {};
    Db::Query q(db);
    return q.exec(QStringLiteral("SELECT value FROM meta WHERE key = 'parse_version';")) && q.next() ? q.textAt(0) : QString();
}

}

DataTransfer::Source DataTransfer::currentSource() const {
    Source out;
    if (m_offlineStore && m_offlineStore->isDatabaseOpen()) {
        out.owner = m_offlineStore->ownerUid();
        out.storePath = m_offlineStore->databasePath();
        out.ftsAvailable = m_offlineStore->ftsAvailable();
    }
    if (m_mediaArchive && m_mediaArchive->isBound()) out.mediaDir = m_mediaArchive->accountDirectory();
    return out;
}

DataTransfer::ImportOutcome DataTransfer::applyImport(const Source& target, const QString& extractedDir, bool pc,
                                                      const std::atomic<bool>& cancel, const Progress& progress) {
    ImportOutcome out;
    const auto scaled = [&progress](qreal from, qreal span) {
        return [&progress, from, span](qreal value) { progress(from + span * value); };
    };
    const auto cancelled = [&]() {
        out.cancelled = cancel.load();
        return out.cancelled;
    };
    if (cancelled()) return out;
    const QString failed = trText("Không gộp được dữ liệu tin nhắn. Hãy thử lại.", "Couldn't merge messages. Please try again.");
    const auto store = ZaloOfflineStore::openWorker(target.storePath, target.ftsAvailable);
    const auto archive = MediaArchive::openWorker(target.mediaDir);
    const QDir extracted(extractedDir);
    const QString snapDb = extracted.filePath(QStringLiteral("offline.db"));
    QVector<ZaloOfflineStore::AttachmentCandidate> attachments;
    if (QFileInfo::exists(snapDb)) {
        if (!store) {
            out.error = failed;
            return out;
        }
        ZaloOfflineStore::MergeOptions options;
        options.owner = target.owner;
        options.cancel = &cancel;
        options.background = true;
        options.progress = scaled(0.0, 0.7);
        out.outdatedParses = snapshotParseVersion(snapDb) != QString::number(Network::kMessageParseVersion);
        const auto merged = pc ? store->mergePcSnapshot(snapDb, options) : store->mergeFromSnapshot(snapDb, options);
        out.messagesAdded = merged.messagesAdded;
        out.conversationsAdded = merged.conversationsAdded;
        out.cancelled = merged.cancelled;
        if (merged.cancelled) return out;
        if (!merged.ok) {
            if (!merged.busy) qWarning("Import merge failed: %s", qPrintable(merged.error));
            out.error = merged.busy ? trText("Zalos đang lưu tin nhắn mới. Hãy thử nhập lại sau ít phút.",
                                             "Zalos is still saving new messages. Try importing again in a few minutes.")
                                    : failed;
            return out;
        }
        attachments = merged.attachments;
    }
    const QString snapIdx = extracted.filePath(QStringLiteral("media_index.db"));
    if (archive && QFileInfo::exists(snapIdx))
        out.mediaAdded = archive->mergeImportedMedia(extractedDir, snapIdx, &cancel, scaled(0.7, 0.25));
    out.restored = restoreAttachments(store.get(), archive.get(), attachments, &cancel);
    out.ok = !cancelled();
    return out;
}

void DataTransfer::finishImport(const ImportOutcome& outcome, const QString& owner) {
    const bool sameAccount = m_offlineStore && m_offlineStore->ownerUid() == owner;
    if (sameAccount) {
        if (outcome.mediaAdded > 0 && m_mediaArchive) m_mediaArchive->reloadAfterImport();
        const bool changed = outcome.messagesAdded > 0 || outcome.conversationsAdded > 0 || !outcome.restored.isEmpty();
        if ((outcome.ok || changed) && m_importRefreshHook) m_importRefreshHook(outcome.outdatedParses);
        if (m_attachmentsRestoredHook && !outcome.restored.isEmpty()) m_attachmentsRestoredHook(outcome.restored);
        if (outcome.ok || changed || outcome.mediaAdded > 0) refreshEstimateAsync();
    }
    const bool ok = outcome.ok && sameAccount;
    const int messages = sameAccount ? outcome.messagesAdded : 0;
    const int media = sameAccount ? outcome.mediaAdded : 0;
    QString message;
    if (ok) {
        message = trText("Đã nhập %1 tin nhắn và %2 tệp media.", "Imported %1 messages and %2 media files.").arg(messages).arg(media);
    } else if (messages > 0 || media > 0) {
        message = trText("Chưa nhập xong: đã có thêm %1 tin nhắn và %2 tệp media. Nhập lại tệp này để lấy phần còn thiếu.",
                         "Import is incomplete: %1 messages and %2 media files were added. Import this file again to get the rest.")
                      .arg(messages).arg(media);
    } else if (outcome.cancelled || !sameAccount) {
        message = trText("Đã hủy nhập dữ liệu hoặc tài khoản đã thay đổi.", "Import cancelled or account changed.");
    } else {
        message = outcome.error;
    }
    setProgressValue(ok ? 1.0 : 0.0);
    finishState(message);
    emit importFinished(ok, messages, media, message);
}

void DataTransfer::finishExport(bool ok, const QString& path, const QString& message) {
    setProgressValue(ok ? 1.0 : 0.0);
    finishState(message);
    emit exportFinished(ok, path, message);
}

void DataTransfer::beginState(bool exporting, const QString& status) {
    m_cancelled->store(false);
    m_busy = true;
    m_exporting = exporting;
    m_progress = 0.0;
    m_statusText = status;
    emit stateChanged();
    emit progressChanged();
}

DataTransfer::Progress DataTransfer::progressReporter(const QPointer<DataTransfer>& self, qreal from, qreal span) {
    auto lastPercent = std::make_shared<int>(-1);
    return [self, from, span, lastPercent](qreal value) {
        const qreal p = from + span * value;
        const int percent = int(p * 100);
        if (percent == *lastPercent) return;
        *lastPercent = percent;
        if (QObject* app = QCoreApplication::instance()) {
            QMetaObject::invokeMethod(app, [self, p]() {
                if (self && self->m_busy) self->setProgressValue(p);
            }, Qt::QueuedConnection);
        }
    };
}

QVector<ZaloOfflineStore::AttachmentCandidate> DataTransfer::restoreAttachments(
    ZaloOfflineStore* store, MediaArchive* archive, const QVector<ZaloOfflineStore::AttachmentCandidate>& candidates,
    const std::atomic<bool>* cancel) {
    QVector<ZaloOfflineStore::AttachmentCandidate> restored;
    if (!store || !archive) return restored;
    auto archived = [archive](const QString& url) { return !url.isEmpty() && !archive->localPathForUrl(url).isEmpty(); };
    for (const auto& candidate : candidates) {
        if (cancel && cancel->load()) break;
        const bool image = candidate.messageType == QLatin1String("image");
        auto effective = candidate;
        effective.href = archived(candidate.href) ? candidate.href
            : image && archived(candidate.mediaUrl) ? candidate.mediaUrl : QString();
        effective.mediaUrl = archived(candidate.mediaUrl) ? candidate.mediaUrl : image ? effective.href : QString();
        if (effective.href.isEmpty() && effective.mediaUrl.isEmpty()) continue;
        archive->reassignMessage(candidate.importedId, candidate.messageId);
        const QString stored = candidate.storedHref.isEmpty() ? candidate.storedMediaUrl : candidate.storedHref;
        if (archived(stored)) continue;
        if (store->restoreAttachment(effective)) restored.append(effective);
    }
    return restored;
}

void DataTransfer::startPcExport(const QString& path, bool messages, bool photos, bool videos, bool files, bool voice,
                                 PcBackup::KeyPtr key) {
    const Source source = currentSource();
    if (source.storePath.isEmpty() || !m_offlineStore->flushBatch()) {
        finishExport(false, path, trText("Không chụp được dữ liệu để xuất.", "Cannot snapshot export data."));
        return;
    }
    beginState(true, trText("Đang xuất dữ liệu Zalo PC…", "Exporting Zalo PC data…"));
    QPointer<DataTransfer> self(this);
    const auto cancelled = m_cancelled;
    const QSet<QString> hidden = m_hiddenThreads ? m_hiddenThreads() : QSet<QString>();
    QThreadPool::globalInstance()->start([self, source, key = std::move(key), path, cancelled, messages, photos, videos, files, voice, hidden]() mutable {
        const Zalos::Core::Platform::ThreadHeapRelease heapRelease;
        const auto finish = [&self, &path](bool ok, const QString& message) {
            if (QObject* app = QCoreApplication::instance()) {
                QMetaObject::invokeMethod(app, [self, path, ok, message]() {
                    if (self) self->finishExport(ok, path, message);
                }, Qt::QueuedConnection);
            }
        };
        const QString& owner = source.owner;
        QTemporaryDir temp(Platform::StorageManager::privateTempDir() + "/zlzip-XXXXXX");
        const QString snapshot = temp.filePath("offline.db");
        if (!temp.isValid() || !ZaloOfflineStore::snapshotAt(source.storePath, snapshot, owner)) {
            finish(false, trText("Không chụp được dữ liệu để xuất.", "Cannot snapshot export data."));
            return;
        }
        QString index;
        if ((photos || videos || files || voice) && !source.mediaDir.isEmpty()) {
            index = temp.filePath("media_index.db");
            const auto archive = MediaArchive::openWorker(source.mediaDir);
            if (!archive || !archive->snapshotIndexTo(index)) {
                finish(false, trText("Không chụp được danh mục media.", "Cannot snapshot media index."));
                return;
            }
        }
        const QString mediaRoot = index.isEmpty() ? QString() : source.mediaDir;
        QString error;
        auto filter = [&](const QString& dbPath, const QString& sql) {
            bool ok = false;
            {
                Db::Database db = Db::Database::open(dbPath, Db::OpenMode::ReadWriteCreate);
                if (db.isOpen()) { Db::Query q(db); ok = q.exec(sql); }
                db.close();
            }
            return ok;
        };
        bool ok = (messages || filter(snapshot, "DELETE FROM messages")) && dropHiddenThreads(snapshot, index, hidden);
        if (ok && !index.isEmpty()) {
            QStringList kinds;
            if (photos) kinds << "'photos'";
            if (videos) kinds << "'videos'";
            if (files) kinds << "'files'";
            if (voice) kinds << "'voice'";
            ok = filter(index, "DELETE FROM media_items WHERE kind NOT IN (" + kinds.join(',') + ')');
        }
        const QString content = temp.filePath("content");
        PcBackup::ExportCounts counts;
        ok = ok && PcBackup::stageExport(snapshot, index, mediaRoot, content, owner, *cancelled, &error, &counts,
                                         progressReporter(self, 0.0, 0.4));
        const int skipped = counts.unsupportedMessages + counts.missingMedia + counts.unsupportedMedia;
        const bool keepExisting = ok && skipped > 0 && QFileInfo::exists(path);
        ok = ok && !keepExisting && PcBackup::pack(content, path, std::move(key), *cancelled, &error, progressReporter(self, 0.4, 0.6));
        key.reset();
        if (!ok) {
            if (cancelled->load()) {
                error = trText("Đã hủy xuất dữ liệu.", "Export cancelled.");
            } else if (keepExisting) {
                error = trText("Bản xuất này thiếu %1 mục nên không ghi đè bản sao lưu đang có. Hãy chọn tên tệp khác.",
                               "This export is missing %1 items, so it did not replace the existing backup. Choose another file name.")
                            .arg(skipped);
            } else {
                error = trText("Không xuất được bản sao lưu Zalo PC. Kiểm tra dung lượng và quyền ghi nơi lưu, hoặc xuất định dạng .zbak.",
                               "Cannot export Zalo PC backup. Check available space and write permissions, or export as .zbak.");
            }
        }
        auto status = error;
        if (ok) {
            status = trText("Đã xuất dữ liệu Zalo PC.", "Zalo PC export complete.");
            if (counts.localNotices > 0) {
                status += QLatin1Char(' ') + trText("Bỏ qua %1 thông báo chỉ có trong Zalos.",
                                                   "Skipped %1 Zalos-only notices.").arg(counts.localNotices);
            }
            if (counts.unsupportedMessages > 0) {
                status += QLatin1Char(' ') + trText("Bỏ qua %1 tin nhắn Zalo PC chưa đọc được; định dạng .zbak vẫn giữ được các tin này.",
                                                   "Skipped %1 messages Zalo PC cannot read; a .zbak export keeps them.").arg(counts.unsupportedMessages);
            }
            if (counts.missingMedia > 0) {
                status += QLatin1Char(' ') + trText("Bỏ qua %1 tệp đính kèm không còn trên máy.",
                                                   "Skipped %1 attachments no longer on this computer.").arg(counts.missingMedia);
            }
            if (counts.unsupportedMedia > 0) {
                status += QLatin1Char(' ') + trText("Bỏ qua %1 tệp đính kèm Zalo PC không nhận được; định dạng .zbak vẫn giữ được các tệp này.",
                                                   "Skipped %1 attachments Zalo PC cannot hold; a .zbak export keeps them.").arg(counts.unsupportedMedia);
            }
        }
        finish(ok, status);
    });
}

void DataTransfer::cancel() {
    if (!m_busy) return;
    m_cancelled->store(true);
}

void DataTransfer::cancelAndWait() {
    cancel();
    const QMutexLocker locker(m_applying.get());
}

}

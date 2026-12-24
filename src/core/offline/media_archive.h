#pragma once

#include <QtQml/qqmlregistration.h>

#include <QCache>
#include <QFile>
#include <QHash>
#include <QMutex>
#include <QObject>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QUrl>
#include <QVariantMap>
#include <QVector>

#include "db/sqlite_db.h"
#include "models/message_model.h"

#include <atomic>
#include <functional>
#include <memory>

class QNetworkAccessManager;
class QNetworkReply;
class QFile;

namespace Zalos::Core::Offline {

class MediaArchive : public QObject {
    Q_OBJECT
    QML_ANONYMOUS

    Q_PROPERTY(bool autoSavePhotos READ autoSavePhotos WRITE setAutoSavePhotos NOTIFY settingsChanged FINAL)
    Q_PROPERTY(bool autoSaveVoice READ autoSaveVoice WRITE setAutoSaveVoice NOTIFY settingsChanged FINAL)
    Q_PROPERTY(bool autoSaveVideos READ autoSaveVideos WRITE setAutoSaveVideos NOTIFY settingsChanged FINAL)
    Q_PROPERTY(bool autoSaveFiles READ autoSaveFiles WRITE setAutoSaveFiles NOTIFY settingsChanged FINAL)
    Q_PROPERTY(int maxAutoSaveMb READ maxAutoSaveMb WRITE setMaxAutoSaveMb NOTIFY settingsChanged FINAL)
    Q_PROPERTY(qint64 totalBytes READ totalBytes NOTIFY statsChanged FINAL)
    Q_PROPERTY(int totalFiles READ totalFiles NOTIFY statsChanged FINAL)
    Q_PROPERTY(int pendingCount READ pendingCount NOTIFY statsChanged FINAL)
    Q_PROPERTY(QVariantMap kindStats READ kindStats NOTIFY statsChanged FINAL)

public:
    struct MediaEntry {
        QString urlHash;
        QString url;
        QString msgId;
        QString cliMsgId;
        QString convId;
        QString kind;
        QString localPath;
        QString fileName;
        qint64 sizeBytes{0};
        qint64 msgTs{0};
        qint64 createdAt{0};
    };

    static constexpr int kMaxConcurrentDownloads = 2;
    static constexpr int kMaxAttempts = 3;

    explicit MediaArchive(QObject* parent = nullptr);
    ~MediaArchive() override;

    bool autoSavePhotos() const { return m_autoSavePhotos; }
    void setAutoSavePhotos(bool enabled);
    bool autoSaveVoice() const { return m_autoSaveVoice; }
    void setAutoSaveVoice(bool enabled);
    bool autoSaveVideos() const { return m_autoSaveVideos; }
    void setAutoSaveVideos(bool enabled);
    bool autoSaveFiles() const { return m_autoSaveFiles; }
    void setAutoSaveFiles(bool enabled);
    int maxAutoSaveMb() const { return m_maxAutoSaveMb; }
    void setMaxAutoSaveMb(int mb);

    qint64 totalBytes() const { return m_totalBytes; }
    int totalFiles() const { return m_totalFiles; }
    int pendingCount() const { return m_pendingCount; }
    QVariantMap kindStats() const { return m_kindStats; }

    static QString accountHashOf(const QString& uid);
    static QString urlHashOf(const QString& url);
    static bool isAllowedCdnUrl(const QUrl& url, bool allowLoopback = false);
    static bool closePartFile(QFile& out, bool writesOk);

    QString accountHash() const { return m_accountHash; }
    QString accountDirectory() const { return m_accountDir; }
    QString indexDatabasePath() const;

    bool bindAccount(const QString& uid);
    void unbindAccount();
    bool isBound() const { return m_db.isOpen() && !m_accountDir.isEmpty(); }

    void enqueueMessage(const QString& convId, const Models::MessageItem& item);
    void rekeyMessage(const QString& convId, const QString& cliMsgId, const QString& newMsgId);
    static QStringList rekeyStatements();
    static QString pickStatement(const QStringList& quotedKinds, int excludedCount);
    void removeForMessage(const QString& convId, const QString& msgId, const QString& cliMsgId = QString());
    bool reassignMessage(const QString& fromMsgId, const QString& toMsgId);
    void removeForConversation(const QString& convId);
    void removeForConversations(const QStringList& convIds);

    struct ConversationUsage {
        QString convId;
        qint64 bytes{0};
        int files{0};
    };
    QVector<ConversationUsage> conversationUsage() const;

    Q_INVOKABLE void clearArchive();
    Q_INVOKABLE void refreshStatsAsync();
    void refreshStatsNow();
    void scheduleStatsRefresh();
    struct Stats {
        qint64 bytes{0};
        int files{0};
        int pending{0};
        QVariantMap kinds;
    };
    static Stats statsAt(const QString& indexPath);
    quint64 beginStatsRead() { return ++m_statsSeq; }
    void applyStatsRead(quint64 seq, const Stats& stats);

    QString localPathForUrl(const QString& url) const;

    bool snapshotIndexTo(const QString& destPath);
    QVector<MediaEntry> listEntries(const QSet<QString>& kinds) const;
    int mergeImportedMedia(const QString& extractedDir, const QString& importedIndexPath,
                           const std::atomic<bool>* cancel = nullptr, const std::function<void(qreal)>& progress = {});
    static std::unique_ptr<MediaArchive> openWorker(const QString& accountDir);
    void reloadAfterImport();

    static QByteArray lookupKey(const QString& url);
    void beginBatch();
    void endBatch();

    void setBaseDirectoryForTesting(const QString& dir) { m_baseDirOverride = dir; }
    void setAllowLoopbackForTesting(bool allow) { m_allowLoopbackForTesting = allow; }
    void setCacheDirectoryForTesting(const QString& dir) { m_cacheDirOverride = dir; }
    int lookupCacheCountForTesting() const {
        QMutexLocker locker(&m_lookupMutex);
        return int(m_lookupCache.count());
    }
    int lookupDbReadsForTesting() const { return m_lookupDbReads.load(); }
    static constexpr int kLookupCacheEntries = 4000;

signals:
    void settingsChanged();
    void statsChanged();
    void mediaArchived(const QString& url, const QString& localPath);

private:
    struct WorkerTag {};
    MediaArchive(WorkerTag, const QString& accountDir);

    struct PendingTask {
        QString urlHash;
        QString url;
        QString msgId;
        QString cliMsgId;
        QString convId;
        QString kind;
        QString fileName;
        qint64 expectedBytes{0};
        qint64 msgTs{0};
        int attempts{0};
    };

    QString baseDirectory() const;
    QString cacheDirectory() const;
    bool isKindEnabled(const QString& kind) const;
    bool openIndexDatabase();
    void closeIndexDatabase();
    void resetLookupCache();
    void rememberLookup(const QString& url, const QString& rel);
    void forgetLookups(const QStringList& urls);
    QString readLookupRow(const QByteArray& key, const QString& dbPath) const;
    void queueUrl(const QString& convId, const QString& msgId, const QString& cliMsgId, const QString& kind,
                  const QString& url, const QString& fileName, qint64 expectedBytes, qint64 msgTs, bool allowRescue = true);
    void startRescue(const QString& urlHash, const QString& src, const QString& url, const QString& msgId,
                     const QString& cliMsgId, const QString& convId, const QString& kind, const QString& fileName,
                     qint64 expectedBytes, qint64 msgTs);
    QString cacheSourceForUrl(const QString& url, const QString& kind) const;
    QString targetPathFor(const QString& kind, const QString& urlHash, const QString& url, const QString& fileName) const;
    QString containedPath(const QString& rel) const;
    static bool isKnownKind(const QString& kind);
    bool insertMediaItem(const QString& urlHash, const QString& url, const QString& msgId, const QString& cliMsgId,
                         const QString& convId, const QString& kind, const QString& localPath, const QString& fileName,
                         qint64 sizeBytes, qint64 msgTs);
    void schedulePump(int delayMs = 25);
    void pumpQueue();
    void startTask(const PendingTask& task, const QUrl& requestUrl, int redirectsLeft);
    void markQueueState(const QString& urlHash, const QString& state, int attempts, qint64 nextRetryMs);
    void removeQueueEntry(const QString& urlHash);
    bool isRemoved(const QString& msgId, const QString& cliMsgId) const;
    void rememberRemoved(const QString& id);
    bool claimQueueOwner(PendingTask* task) const;
    void removeFilesForWhere(const QString& whereClause, const QVariantList& binds);

    QString m_uid;
    QString m_accountHash;
    QString m_accountDir;
    QString m_baseDirOverride;
    QString m_cacheDirOverride;
    bool m_allowLoopbackForTesting{false};

    bool m_autoSavePhotos{true};
    bool m_autoSaveVoice{true};
    bool m_autoSaveVideos{true};
    bool m_autoSaveFiles{true};
    int m_maxAutoSaveMb{25};

    qint64 m_totalBytes{0};
    int m_totalFiles{0};
    int m_pendingCount{0};
    QVariantMap m_kindStats;
    quint64 m_statsSeq{0};

    Db::Database m_db;
    static constexpr int kRekeyStatementCount = 4;
    std::unique_ptr<Db::Query> m_rekeyQueries[kRekeyStatementCount];
    std::unique_ptr<Db::Query> m_pathByHashQuery;
    std::unique_ptr<Db::Query> m_deleteByHashQuery;
    std::unique_ptr<Db::Query> m_upsertQueueQuery;
    void resetCachedQueries();
    mutable QMutex m_lookupMutex;
    struct LookupEntry {
        QString rel;
        quint64 missEpoch{0};
    };
    mutable QCache<QByteArray, LookupEntry> m_lookupCache{kLookupCacheEntries};
    quint64 m_lookupGen{0};
    quint64 m_lookupMissEpoch{0};
    QString m_lookupRoot;
    QString m_lookupDbPath;
    mutable std::atomic<int> m_lookupDbReads{0};
    int m_batchDepth{0};
    QSet<QString> m_rescuing;
    static constexpr int kMaxRemovedIds = 4096;
    QSet<QString> m_removedIds;
    QStringList m_removedOrder;
    QSet<QString> m_rescueFailed;
    bool m_batchOpen{false};

    QNetworkAccessManager* m_nam{nullptr};
    QTimer* m_pumpTimer{nullptr};
    QTimer* m_statsTimer{nullptr};
    QSet<QString> m_inFlight;
    QSet<QString> m_sslFailedHosts;
    QSet<QNetworkReply*> m_activeReplies;
};

}

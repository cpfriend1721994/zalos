#pragma once

#include <QtQml/qqmlregistration.h>

#include <QMutex>
#include <QObject>
#include <QPointer>
#include <QSet>
#include <QString>
#include <QVariantMap>

#include <atomic>
#include <functional>
#include <memory>
#include "pc_backup.h"
#include "offline_store.h"

namespace Zalos::Core::Offline {

class MediaArchive;
class ZaloOfflineStore;

class DataTransfer : public QObject {
    Q_OBJECT
    QML_ANONYMOUS

    Q_PROPERTY(bool busy READ busy NOTIFY stateChanged FINAL)
    Q_PROPERTY(bool exporting READ exporting NOTIFY stateChanged FINAL)
    Q_PROPERTY(qreal progress READ progress NOTIFY progressChanged FINAL)
    Q_PROPERTY(QString statusText READ statusText NOTIFY stateChanged FINAL)
    Q_PROPERTY(QVariantMap estimate READ estimate NOTIFY estimateChanged FINAL)
    Q_PROPERTY(int estimateRevision READ estimateRevision NOTIFY estimateChanged FINAL)

public:
    explicit DataTransfer(ZaloOfflineStore* offlineStore, MediaArchive* mediaArchive, QObject* parent = nullptr);
    ~DataTransfer() override;

    bool busy() const { return m_busy; }
    bool exporting() const { return m_exporting; }
    qreal progress() const { return m_progress; }
    QString statusText() const { return m_statusText; }
    QVariantMap estimate() const { return m_estimate; }
    int estimateRevision() const { return m_estimateRevision; }

    void setAppVersion(const QString& version) { m_appVersion = version; }
    static void setLanguage(const QString& language);
    void setImportRefreshHook(std::function<void(bool outdatedParses)> hook) { m_importRefreshHook = std::move(hook); }
    using AttachmentsRestoredHook = std::function<void(const QVector<ZaloOfflineStore::AttachmentCandidate>&)>;
    void setAttachmentsRestoredHook(AttachmentsRestoredHook hook) { m_attachmentsRestoredHook = std::move(hook); }
    using PcKeyResult = std::function<void(PcBackup::KeyPtr)>;
    using PcKeyProvider = std::function<void(const QString&, PcKeyResult)>;
    void setPcKeyProvider(PcKeyProvider provider) { m_pcKeyProvider = std::move(provider); }
    using HiddenThreadsProvider = std::function<QSet<QString>()>;
    void setHiddenThreadsProvider(HiddenThreadsProvider provider) { m_hiddenThreads = std::move(provider); }

    Q_INVOKABLE void refreshEstimateAsync();
    Q_INVOKABLE qint64 estimatedBytes(bool includeMessages, bool includePhotos, bool includeVideos,
                                      bool includeFiles, bool includeVoice) const;
    Q_INVOKABLE void startExport(const QString& destPath, bool includeMessages, bool includePhotos,
                                   bool includeVideos, bool includeFiles, bool includeVoice);
    Q_INVOKABLE void startPcBackupExport(const QString& destPath, bool includeMessages, bool includePhotos,
                                        bool includeVideos, bool includeFiles, bool includeVoice);
    Q_INVOKABLE void startImport(const QString& srcPath);
    Q_INVOKABLE void cancel();
    void cancelAndWait();

    static QString normalizeLocalPath(const QString& pathOrUrl);
    static QVector<ZaloOfflineStore::AttachmentCandidate> restoreAttachments(
        ZaloOfflineStore* store, MediaArchive* archive, const QVector<ZaloOfflineStore::AttachmentCandidate>& candidates,
        const std::atomic<bool>* cancel = nullptr);

signals:
    void stateChanged();
    void progressChanged();
    void estimateChanged();
    void exportFinished(bool ok, const QString& destPath, const QString& message);
    void importFinished(bool ok, int messagesAdded, int mediaAdded, const QString& message);

private:
    struct Source {
        QString owner;
        QString storePath;
        QString mediaDir;
        bool ftsAvailable{false};
    };
    struct ImportOutcome {
        bool ok{false};
        bool cancelled{false};
        int messagesAdded{0};
        int conversationsAdded{0};
        int mediaAdded{0};
        bool outdatedParses{false};
        QString error;
        QVector<ZaloOfflineStore::AttachmentCandidate> restored;
    };
    using Progress = std::function<void(qreal)>;
    Source currentSource() const;
    static ImportOutcome applyImport(const Source& target, const QString& extractedDir, bool pc,
                                     const std::atomic<bool>& cancel, const Progress& progress);
    void finishImport(const ImportOutcome& outcome, const QString& owner);
    void finishExport(bool ok, const QString& path, const QString& message);
    void beginState(bool exporting, const QString& status);
    static Progress progressReporter(const QPointer<DataTransfer>& self, qreal from, qreal span);
    void resolvePcKey(const QString& owner, bool exporting, std::function<void(PcBackup::KeyPtr, QString)> done);
    void importArchive(const QString& path, const QString& accountHash, PcBackup::KeyPtr key);
    void startPcExport(const QString& path, bool messages, bool photos, bool videos, bool files, bool voice,
                       PcBackup::KeyPtr key);
    QString currentAccountHash() const;
    void setProgressValue(qreal value);
    void finishState(const QString& status);

    ZaloOfflineStore* m_offlineStore{nullptr};
    MediaArchive* m_mediaArchive{nullptr};
    QString m_appVersion{QStringLiteral("1.7.2")};
    std::function<void(bool)> m_importRefreshHook;
    AttachmentsRestoredHook m_attachmentsRestoredHook;
    PcKeyProvider m_pcKeyProvider;
    HiddenThreadsProvider m_hiddenThreads;

    bool m_busy{false};
    bool m_exporting{false};
    qreal m_progress{0.0};
    QString m_statusText;
    QVariantMap m_estimate;
    int m_estimateRevision{0};
    quint64 m_estimateSeq{0};
    void applyEstimate(const ZaloOfflineStore::ExportSummary& dbSum, const QVariantMap& kStats);
    std::shared_ptr<std::atomic<bool>> m_cancelled{std::make_shared<std::atomic<bool>>(false)};
    std::shared_ptr<QMutex> m_applying{std::make_shared<QMutex>()};
};

}

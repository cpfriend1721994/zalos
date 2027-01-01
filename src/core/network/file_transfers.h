#pragma once

#include <QByteArray>
#include <QHash>
#include <QSet>
#include <QStringList>
#include <QUrl>

#include <functional>
#include <memory>

#include "session_service.h"

Q_MOC_INCLUDE("views/file_state_views.h")

class QNetworkReply;

namespace Zalos::Core::Fs { enum class FolderError : quint8; }
namespace Zalos::Core::Offline { class MediaArchive; }
namespace Zalos::Core::Views { class FileStateView; }

namespace Zalos::Core::Network {

class FileTransfers : public SessionService {
    Q_OBJECT
    QML_ANONYMOUS
    Q_PROPERTY(QString directory READ directory NOTIFY directoryChanged FINAL)

public:
    static constexpr int kMaxIdleStates = 256;
    static constexpr int kAvailabilityWaitMs = 4000;
    enum class Origin { Message, Internal };
    using Canceller = std::function<void()>;
    using BytesReady = std::function<void(const QByteArray& data, const QString& error)>;

    struct Hooks : ServiceHooks {
        std::function<ZaloSession*()> network;
        std::function<bool(const QString& url)> isLocalEcho;
        std::function<bool(const QString& url)> isFolder;
        std::function<bool(const QString& path)> openLocal;
    };

    FileTransfers(Hooks hooks, Offline::MediaArchive* archive, QObject* parent = nullptr);
    ~FileTransfers() override;

    QString directory() const;
    void fetchBytes(const QString& url, BytesReady done);
    Canceller download(const QString& url, const QString& path, Origin origin, std::function<void(const QString& error)> done,
                       std::function<void(qint64, qint64)> progress = {});
    void openRemote(const QString& url, const QString& fileName, const QString& goneText, bool openAfter);
    void checkAvailable(const QString& url, Origin origin, std::function<void(const QString& error)> done);
    void beginUpload(const QString& msgId, Canceller cancel);
    void setUploadProgress(const QString& msgId, double ratio);
    void endUpload(const QString& msgId);
    void reset();
    void dropUnusedStates();
    void setTimingsForTesting(int resumeDelayMs, int availabilityWaitMs) {
        m_resumeDelayOverrideMs = resumeDelayMs;
        m_availabilityWaitMs = availabilityWaitMs;
    }

    Q_INVOKABLE void open(const QString& url, const QString& fileName, bool folder = false);
    Q_INVOKABLE void save(const QString& url, const QString& fileName, bool folder = false);
    Q_INVOKABLE void cancel(const QString& url);
    Q_INVOKABLE Zalos::Core::Views::FileStateView* stateOf(const QString& url);
    Q_INVOKABLE Zalos::Core::Views::FileStateView* uploadOf(const QString& msgId);
    Q_INVOKABLE void cancelUpload(const QString& msgId);
    Q_INVOKABLE void reveal(const QString& path);
    Q_INVOKABLE void setDirectory(const QString& urlOrPath);
    Q_INVOKABLE QString fileUrl(const QString& fileName) const;
    Q_INVOKABLE QString timestampedFileUrl(const QString& fileName) const;
    Q_INVOKABLE void prepareVideo(const QString& url);
    Q_INVOKABLE static bool isVideoName(const QString& nameOrUrl);

    static QString mediaFileName(const QString& url);
    static bool isGoneError(const QString& error);
    static bool pathWithinRoots(const QString& path, const QStringList& roots);

signals:
    void directoryChanged();
    void videoReady(const QString& originalUrl, const QString& localFileUrl, const QString& error);

private:
    struct Transfer;
    struct FolderJob;

    static void requestTransfer(const std::shared_ptr<Transfer>& job);
    static void receiveTransfer(const std::shared_ptr<Transfer>& job, QNetworkReply* reply);
    static void resumeOrFail(const std::shared_ptr<Transfer>& job, const QString& error, bool transient);
    QNetworkReply* get(const QUrl& url) const;
    void fetchRemoteBytes(const QUrl& url, BytesReady done);
    bool isOwnLocalFile(const QString& path, const QString& url) const;
    QString newFilePath(const QString& url, const QString& fileName) const;
    void applyState(Views::FileStateView* view, bool recheckPath);
    void refreshState(const QString& url, bool recheckPath);
    void resetStates();
    void ensureDownloadIndex() const;
    QString knownDownloadPath(const QString& key) const;
    void rememberDownload(const QString& key, const QString& path);
    void openFolder(const QString& url, const QString& fileName, const QString& key, bool openAfter);
    void unpackFolder(const std::shared_ptr<FolderJob>& job, const QString& zipPath);
    void showFolderProgress(const std::shared_ptr<FolderJob>& job, double ratio);
    void closeFolderJob(const std::shared_ptr<FolderJob>& job);
    void stopFolderJobs();
    QString folderProblem(Fs::FolderError error) const;

    Hooks m_hooks;
    Offline::MediaArchive* m_archive;
    QSet<QString> m_inFlight;
    QHash<QString, double> m_progress;
    QHash<QString, Canceller> m_cancels;
    QHash<QString, std::shared_ptr<FolderJob>> m_folderJobs;
    QHash<QString, Views::FileStateView*> m_states;
    QStringList m_stateOrder;
    QSet<QString> m_staleStates;
    mutable QHash<QString, QString> m_downloadIndex;
    mutable bool m_downloadIndexLoaded{false};
    int m_resumeDelayOverrideMs{-1};
    int m_availabilityWaitMs{kAvailabilityWaitMs};
};

}

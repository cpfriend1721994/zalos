#include "file_transfers.h"

#include "base/file_name_policy.h"
#include "download_resume.h"
#include "fs/file_utils.h"
#include "guarded_network_access_manager.h"
#include "media/media_utils.h"
#include "offline/media_archive.h"
#include "base/app_settings.h"
#include "base/background_job.h"
#include "base/memory_tuning.h"
#include "platform/file_reveal.h"
#include "platform/storage_manager.h"
#include "base/url_policy.h"
#include "views/file_state_views.h"
#include "message_parse_helpers.h"
#include "zalo_session.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPointer>
#include <QSaveFile>
#include <QStandardPaths>
#include <QTimer>

#include <memory>
#include <utility>

namespace Zalos::Core::Network {

using namespace Detail;

namespace {

constexpr qint64 kMaxFetchBytes = 64LL * 1024 * 1024;
const QString kDownloadCancelled = QStringLiteral("cancelled");
const QString kDownloadBroken = QStringLiteral("connection_closed");

QString uploadKeyOf(const QString& msgId) { return QStringLiteral("upload:") + msgId; }

QString downloadIndexKeyOf(const QString& url) {
    if (url.isEmpty()) return {};
    return QStringLiteral("downloadIndex/")
           + QString::fromLatin1(QCryptographicHash::hash(url.toUtf8(), QCryptographicHash::Md5).toHex());
}

void copyLocalFileTo(const QString& source, const QString& path, const std::function<void(const QString& error)>& done) {
    runOffThread(
        [source, path]() {
            QFile::remove(path);
            return QFile::copy(source, path) && QFile::setPermissions(path, QFile::ReadOwner | QFile::WriteOwner);
        },
        [done](bool copied) { done(copied ? QString() : QStringLiteral("local_file_error")); });
}

using LocalFile = QPair<QByteArray, QString>;

LocalFile readLocalFile(const QString& path, qint64 maxBytes) {
    const Zalos::Core::ThreadHeapRelease heapRelease;
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return {QByteArray(), QStringLiteral("local_file_error")};
    if (f.size() > maxBytes) return {QByteArray(), QStringLiteral("file_too_large")};
    return {f.readAll(), QString()};
}

void readLocalFileOffThread(FileTransfers* owner, const QString& path, qint64 maxBytes,
                            std::function<void(const QByteArray&, const QString&)> done) {
    runInBackground<LocalFile>(
        owner, [path, maxBytes]() { return readLocalFile(path, maxBytes); },
        [done = std::move(done)](const LocalFile& file) { done(file.first, file.second); });
}

}

struct FileTransfers::Transfer {
    QPointer<FileTransfers> owner;
    Origin origin{Origin::Message};
    QUrl url;
    std::unique_ptr<QSaveFile> out;
    std::function<void(const QString& error)> done;
    std::function<void(qint64, qint64)> progress;
    QPointer<QNetworkReply> reply;
    QPointer<QNetworkAccessManager> manager;
    QNetworkRequest answered;
    QByteArray etag;
    qint64 received{0};
    qint64 total{-1};
    qint64 shown{0};
    int resumes{0};
    bool resuming{false};
    bool waiting{false};
    bool writeFailed{false};
    bool cancelled{false};

    bool write(const QByteArray& chunk) {
        if (chunk.isEmpty()) return true;
        if (out->write(chunk) != chunk.size()) return false;
        received += chunk.size();
        if (owner && progress && received > shown) {
            shown = received;
            progress(received, total);
        }
        return true;
    }

    bool rewind() {
        if (received > 0 && !(out->resize(0) && out->seek(0))) return false;
        received = 0;
        return true;
    }

    void finish(const QString& error) {
        if (!out) return;
        const bool keep = owner && error.isEmpty();
        if (!keep) out->cancelWriting();
        const bool saved = keep && out->commit();
        out.reset();
        if (owner) done(error.isEmpty() && !saved ? QStringLiteral("local_file_error") : error);
    }
};

FileTransfers::FileTransfers(Hooks hooks, Offline::MediaArchive* archive, QObject* parent)
    : SessionService(hooks, parent), m_hooks(std::move(hooks)), m_archive(archive) {
    if (auto* app = QCoreApplication::instance()) connect(app, &QCoreApplication::aboutToQuit, this, [this]() { stopFolderJobs(); });
}

void FileTransfers::reset() {
    stopFolderJobs();
    m_inFlight.clear();
    m_progress.clear();
    m_cancels.clear();
    resetStates();
}

void FileTransfers::beginUpload(const QString& msgId, Canceller cancel) {
    const QString key = uploadKeyOf(msgId);
    m_progress.insert(key, 0.0);
    m_cancels.insert(key, std::move(cancel));
    refreshState(key, false);
}

void FileTransfers::setUploadProgress(const QString& msgId, double ratio) {
    const QString key = uploadKeyOf(msgId);
    if (!m_progress.contains(key)) return;
    if (ratio >= 1.0) {
        endUpload(msgId);
        return;
    }
    m_progress.insert(key, qMax(0.0, ratio));
    refreshState(key, false);
}

void FileTransfers::endUpload(const QString& msgId) {
    const QString key = uploadKeyOf(msgId);
    m_cancels.remove(key);
    if (m_progress.remove(key)) refreshState(key, false);
}

Zalos::Core::Views::FileStateView* FileTransfers::uploadOf(const QString& msgId) { return stateOf(uploadKeyOf(msgId)); }

void FileTransfers::cancelUpload(const QString& msgId) { cancel(uploadKeyOf(msgId)); }

void FileTransfers::checkAvailable(const QString& url, Origin origin, std::function<void(const QString& error)> done) {
    const QUrl target(url);
    const QString known = knownDownloadPath(downloadIndexKeyOf(url));
    const QString archived = m_archive->localPathForUrl(url);
    if ((!known.isEmpty() && QFileInfo::exists(known)) || (!archived.isEmpty() && QFileInfo::exists(archived))
        || !UrlPolicy::isWebUrl(target) || (origin == Origin::Message && !Offline::MediaArchive::isAllowedCdnUrl(target))) {
        done(QString());
        return;
    }
    struct Check {
        bool over{false};
        QPointer<QNetworkReply> reply;
        std::function<void(const QString& error)> done;
        void finish(const QString& error) {
            if (over) return;
            over = true;
            done(error);
        }
    };
    const auto check = std::make_shared<Check>();
    check->done = std::move(done);
    const QPointer<FileTransfers> self(this);
    QTimer::singleShot(m_availabilityWaitMs, this, [check]() {
        check->finish(QString());
        if (check->reply) check->reply->abort();
    });
    startGuardedGet(
        [self, check, origin](const QUrl& hop) -> QNetworkReply* {
            if (!self || check->over) return nullptr;
            if (origin == Origin::Message && !Offline::MediaArchive::isAllowedRedirectHop(hop)) return nullptr;
            check->reply = self->get(hop);
            return check->reply;
        },
        target, 0,
        [self, check](QNetworkReply* reply) {
            const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            reply->abort();
            reply->deleteLater();
            if (self) check->finish(status >= 400 ? QStringLiteral("HTTP %1").arg(status) : QString());
        },
        [self, check](const QString& error, QNetworkReply::NetworkError) {
            if (self) check->finish(error);
        });
}

QNetworkReply* FileTransfers::get(const QUrl& url) const {
    ZaloSession* s = m_hooks.network();
    return s ? s->getWithCookies(url, true) : nullptr;
}

void FileTransfers::fetchBytes(const QString& url, std::function<void(const QByteArray&, const QString&)> done) {
    const QUrl u(url);
    const QPointer<FileTransfers> guard(this);
    if (u.isLocalFile()) {
        readLocalFileOffThread(this, u.toLocalFile(), kMaxFetchBytes, std::move(done));
        return;
    }
    const QString archivedLocal = m_archive->localPathForUrl(url);
    if (!archivedLocal.isEmpty()) {
        readLocalFileOffThread(this, archivedLocal, kMaxFetchBytes,
            [guard, u, done](const QByteArray& bytes, const QString& error) {
                if (error.isEmpty()) {
                    done(bytes, QString());
                } else if (guard) {
                    guard->fetchRemoteBytes(u, done);
                }
            });
        return;
    }
    fetchRemoteBytes(u, std::move(done));
}

void FileTransfers::fetchRemoteBytes(const QUrl& u, std::function<void(const QByteArray&, const QString&)> done) {
    if (!UrlPolicy::isWebUrl(u)) {
        done({}, QStringLiteral("unsupported_url"));
        return;
    }
    QPointer<FileTransfers> guard(this);
    startGuardedGet(
        [guard](const QUrl& target) -> QNetworkReply* {
            if (!guard) return nullptr;
            return guard->get(target);
        },
        u, 0,
        [guard, done](QNetworkReply* reply) {
            if (!guard) {
                reply->abort();
                reply->deleteLater();
                return;
            }
            auto tooLarge = std::make_shared<bool>(false);
            connect(reply, &QNetworkReply::downloadProgress, reply, [reply, tooLarge](qint64 received, qint64 total) {
                if (*tooLarge) return;
                if (received > kMaxFetchBytes || (total > 0 && total > kMaxFetchBytes)) {
                    *tooLarge = true;
                    reply->abort();
                }
            });
            connect(reply, &QNetworkReply::finished, reply, [guard, reply, tooLarge, done]() {
                reply->deleteLater();
                if (!guard) return;
                if (*tooLarge || reply->bytesAvailable() > kMaxFetchBytes) {
                    done({}, QStringLiteral("response_too_large"));
                    return;
                }
                if (reply->error() != QNetworkReply::NoError) {
                    const int http = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
                    done({}, http > 0 ? QStringLiteral("HTTP %1").arg(http) : reply->errorString());
                    return;
                }
                done(reply->readAll(), QString());
            });
        },
        [guard, done](const QString& error, QNetworkReply::NetworkError) {
            if (guard) done({}, error);
        });
}

QString FileTransfers::mediaFileName(const QString& url) {
    const QUrl u(url);
    QString name = FileNamePolicy::sanitize(u.fileName());
    if (name.isEmpty() || !name.contains('.') || name.compare(QLatin1String("renewMedia"), Qt::CaseInsensitive) == 0) {
        const QString lower = url.toLower();
        const bool isVid = lower.contains(QLatin1String("video")) || FileNamePolicy::isVideoName(u.path());
        name = QStringLiteral("zalo-%1.%2")
                   .arg(QDateTime::currentDateTime().toString("yyyyMMdd-HHmmss"),
                        isVid ? QStringLiteral("mp4") : QStringLiteral("jpg"));
    }
    return name;
}

QString FileTransfers::fileUrl(const QString& fileName) const {
    return QUrl::fromLocalFile(QDir(directory()).filePath(fileName)).toString();
}

QString FileTransfers::timestampedFileUrl(const QString& fileName) const {
    return QUrl::fromLocalFile(Media::MediaUtils::availableTimestampedPath(
        directory(), fileName, QDateTime::currentDateTime())).toString();
}

void FileTransfers::open(const QString& url, const QString& fileName, bool folder) {
    if (folder || m_hooks.isFolder(url)) {
        openFolder(url, fileName, downloadIndexKeyOf(url), true);
        return;
    }
    openRemote(url, fileName, t("File không còn tồn tại trên hệ thống", "The file no longer exists on the server"), true);
}

void FileTransfers::save(const QString& url, const QString& fileName, bool folder) {
    if (folder || m_hooks.isFolder(url)) {
        openFolder(url, fileName, downloadIndexKeyOf(url), false);
        return;
    }
    openRemote(url, fileName, t("File không còn tồn tại trên hệ thống", "The file no longer exists on the server"), false);
}

bool FileTransfers::isVideoName(const QString& nameOrUrl) {
    return FileNamePolicy::isVideoName(nameOrUrl) || FileNamePolicy::isVideoName(QUrl(nameOrUrl).path());
}

void FileTransfers::prepareVideo(const QString& url) {
    if (url.isEmpty()) {
        emit videoReady(url, QString(), QStringLiteral("empty_url"));
        return;
    }
    const QUrl parsed(url);
    if (parsed.isLocalFile() || (!parsed.scheme().startsWith(QLatin1String("http"), Qt::CaseInsensitive) && QFileInfo::exists(url))) {
        const QString localPath = parsed.isLocalFile() ? parsed.toLocalFile() : url;
        if (QFileInfo::exists(localPath)) {
            emit videoReady(url, QUrl::fromLocalFile(localPath).toString(), QString());
        } else {
            emit videoReady(url, QString(), QStringLiteral("local_file_missing"));
        }
        return;
    }
    const QString archivedVideo = m_archive->localPathForUrl(url);
    if (!archivedVideo.isEmpty() && QFileInfo::exists(archivedVideo)) {
        emit videoReady(url, QUrl::fromLocalFile(archivedVideo).toString(), QString());
        return;
    }
    const QString cacheDir = QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + QStringLiteral("/videos");
    QDir().mkpath(cacheDir);
    QString suffix = QFileInfo(parsed.path()).suffix().toLower();
    if (!FileNamePolicy::isVideoExt(suffix)) suffix = QStringLiteral("mp4");
    const QString hash = QString::fromLatin1(QCryptographicHash::hash(url.toUtf8(), QCryptographicHash::Sha1).toHex());
    const QString cachePath = cacheDir + QLatin1Char('/') + hash + QLatin1Char('.') + suffix;
    const QFileInfo existing(cachePath);
    if (existing.exists() && existing.size() > 0) {
        emit videoReady(url, QUrl::fromLocalFile(cachePath).toString(), QString());
        return;
    }
    const QString key = QStringLiteral("video:") + hash;
    if (m_inFlight.contains(key)) return;
    m_inFlight.insert(key);
    download(url, cachePath, Origin::Message, [this, url, cachePath, key](const QString& error) {
        m_inFlight.remove(key);
        if (!error.isEmpty()) {
            emit videoReady(url, QString(), error);
            return;
        }
        emit videoReady(url, QUrl::fromLocalFile(cachePath).toString(), QString());
    });
}

bool FileTransfers::isGoneError(const QString& error) {
    return error == QLatin1String("HTTP 403") || error == QLatin1String("HTTP 404") || error == QLatin1String("HTTP 410");
}

QString FileTransfers::newFilePath(const QString& url, const QString& fileName) const {
    const QString dir = directory();
    QDir().mkpath(dir);
    const QString safe = QFileInfo(fileName).fileName();
    return Fs::FileUtils::uniqueFilePath(dir, safe.isEmpty() ? mediaFileName(url) : safe);
}

void FileTransfers::openRemote(const QString& url, const QString& fileName, const QString& goneText, bool openAfter) {
    if (url.isEmpty()) {
        notice(t("Tệp này không còn đường dẫn tải.", "This file has no download link."));
        return;
    }
    const QString key = downloadIndexKeyOf(url);
    const QString known = knownDownloadPath(key);
    if (!known.isEmpty() && QFileInfo::exists(known)) {
        if (openAfter) {
            m_hooks.openLocal(known);
        } else {
            notice(t("Tệp đã có tại ", "File is already saved at ") + known);
        }
        return;
    }
    const QString archivedFile = m_archive->localPathForUrl(url);
    const bool hasArchived = !archivedFile.isEmpty() && QFileInfo::exists(archivedFile);
    if (hasArchived && openAfter) {
        m_hooks.openLocal(archivedFile);
        return;
    }
    const auto startDownload = [this, url, fileName, goneText, openAfter, key]() {
        if (m_inFlight.contains(key)) {
            notice(t("Tệp đang được tải, vui lòng chờ...", "The file is still downloading..."));
            return;
        }
        const QString path = newFilePath(url, fileName);
        m_inFlight.insert(key);
        m_progress.insert(url, 0.0);
        refreshState(url, false);
        notice(t("Đang tải ", "Downloading ") + QFileInfo(path).fileName() + "...");
        const Canceller canceller = download(url, path, Origin::Message, [this, url, path, key, goneText, openAfter](const QString& error) {
            m_inFlight.remove(key);
            m_progress.remove(url);
            m_cancels.remove(url);
            refreshState(url, true);
            if (error == kDownloadCancelled) {
                notice(t("Đã hủy tải tệp", "Download cancelled"));
                return;
            }
            if (isGoneError(error)) {
                notice(goneText);
                return;
            }
            if (!error.isEmpty()) {
                notice(t("Tải tệp thất bại", "Download failed") + " (" + err(error, 0) + ")");
                return;
            }
            rememberDownload(key, path);
            refreshState(url, true);
            notice(t("Đã tải về ", "Downloaded to ") + path);
            if (openAfter) m_hooks.openLocal(path);
        }, [this, url](qint64 received, qint64 total) {
            if (total <= 0) return;
            const double ratio = qBound(0.0, double(received) / double(total), 1.0);
            if (int(ratio * 20) == int(m_progress.value(url, -1.0) * 20)) return;
            m_progress.insert(url, ratio);
            refreshState(url, false);
        });
        if (canceller && m_inFlight.contains(key)) m_cancels.insert(url, canceller);
    };
    if (!hasArchived) {
        startDownload();
        return;
    }
    if (m_inFlight.contains(key)) {
        notice(t("Tệp đang được tải, vui lòng chờ...", "The file is still downloading..."));
        return;
    }
    const QString destPath = newFilePath(url, fileName);
    m_inFlight.insert(key);
    QPointer<FileTransfers> self(this);
    runOffThread([archivedFile, destPath]() { return QFile::copy(archivedFile, destPath); },
                 [self, url, key, destPath, startDownload](bool copied) {
                     if (!self) return;
                     self->m_inFlight.remove(key);
                     if (!copied) {
                         startDownload();
                         return;
                     }
                     self->rememberDownload(key, destPath);
                     self->refreshState(url, true);
                     self->notice(self->t("Đã tải về ", "Downloaded to ") + destPath);
                 });
}

Zalos::Core::Views::FileStateView* FileTransfers::stateOf(const QString& url) {
    const auto found = m_states.constFind(url);
    if (found != m_states.constEnd()) {
        if (m_staleStates.remove(url)) applyState(found.value(), true);
        return found.value();
    }
    auto* view = new Views::FileStateView(url, downloadIndexKeyOf(url), this);
    m_states.insert(url, view);
    m_stateOrder.append(url);
    applyState(view, true);
    if (m_stateOrder.size() >= 2 * kMaxIdleStates) dropUnusedStates();
    return view;
}

void FileTransfers::dropUnusedStates() {
    QStringList kept;
    const qsizetype recent = m_stateOrder.size() - kMaxIdleStates;
    for (qsizetype i = 0; i < m_stateOrder.size(); ++i) {
        const QString& url = m_stateOrder.at(i);
        Views::FileStateView* view = m_states.value(url);
        if (i >= recent || view->downloading() || view->watched()) {
            kept.append(url);
            continue;
        }
        m_states.remove(url);
        m_staleStates.remove(url);
        view->deleteLater();
    }
    m_stateOrder = std::move(kept);
}

void FileTransfers::applyState(Views::FileStateView* view, bool recheckPath) {
    const auto progress = m_progress.constFind(view->url());
    const bool downloading = progress != m_progress.constEnd();
    QString path = view->path();
    qint64 size = view->size();
    if (recheckPath) {
        const QString known = knownDownloadPath(view->indexKey());
        const QFileInfo info(known);
        const bool present = !known.isEmpty() && info.exists();
        path = present ? known : QString();
        size = present && info.isFile() ? info.size() : 0;
    }
    view->apply(downloading, downloading ? *progress : 0.0, path, size);
}

void FileTransfers::refreshState(const QString& url, bool recheckPath) {
    const auto found = m_states.constFind(url);
    if (found == m_states.constEnd()) return;
    const bool stale = m_staleStates.remove(url);
    applyState(found.value(), recheckPath || stale);
}

void FileTransfers::resetStates() {
    m_staleStates.clear();
    m_staleStates.reserve(m_states.size());
    for (auto it = m_states.cbegin(); it != m_states.cend(); ++it) {
        it.value()->apply(false, 0.0, QString(), 0);
        m_staleStates.insert(it.key());
    }
}

void FileTransfers::ensureDownloadIndex() const {
    if (m_downloadIndexLoaded) return;
    m_downloadIndexLoaded = true;
    AppSettings::Scope settings(QStringLiteral("downloadIndex"));
    for (const QString& name : settings.childKeys()) {
        const QString path = settings.value(name).toString();
        if (!path.isEmpty() && QFileInfo::exists(path)) m_downloadIndex.insert(QStringLiteral("downloadIndex/") + name, path);
        else settings.remove(name);
    }
}

QString FileTransfers::knownDownloadPath(const QString& key) const {
    ensureDownloadIndex();
    return m_downloadIndex.value(key);
}

void FileTransfers::rememberDownload(const QString& key, const QString& path) {
    ensureDownloadIndex();
    m_downloadIndex.insert(key, path);
    AppSettings::setValue(key, path);
}

QString FileTransfers::directory() const {
    const QString chosen = AppSettings::value(QStringLiteral("settings/downloadDir")).toString();
    if (!chosen.isEmpty() && QFileInfo(chosen).isDir()) return chosen;
    return QDir(QStandardPaths::writableLocation(QStandardPaths::DownloadLocation)).filePath("Zalos");
}

void FileTransfers::setDirectory(const QString& urlOrPath) {
    const QUrl u(urlOrPath);
    const QString path = u.isLocalFile() ? u.toLocalFile() : urlOrPath;
    AppSettings::Scope settings;
    if (path.isEmpty()) settings.remove(QStringLiteral("settings/downloadDir"));
    else if (QFileInfo(path).isDir()) settings.setValue(QStringLiteral("settings/downloadDir"), path);
    else return;
    emit directoryChanged();
}

void FileTransfers::reveal(const QString& path) {
    if (path.isEmpty() || !QFileInfo::exists(path)) {
        notice(t("Không tìm thấy tệp trên máy.", "The file wasn't found on this computer."));
        return;
    }
    Platform::revealInFileManager(this, path, [this](const QString& dir) { m_hooks.openLocal(dir); });
}

bool FileTransfers::pathWithinRoots(const QString& path, const QStringList& roots) {
    const QString file = QFileInfo(path).canonicalFilePath();
    if (file.isEmpty()) return false;
    for (const QString& root : roots) {
        const QString base = QFileInfo(root).canonicalFilePath();
        if (!base.isEmpty() && file.startsWith(base + QLatin1Char('/'))) return true;
    }
    return false;
}

bool FileTransfers::isOwnLocalFile(const QString& path, const QString& url) const {
    const QStringList roots{
        m_archive->accountDirectory(),
        Platform::StorageManager::privateTempDir(),
        QStandardPaths::writableLocation(QStandardPaths::CacheLocation),
    };
    return pathWithinRoots(path, roots) || m_hooks.isLocalEcho(url);
}

FileTransfers::Canceller FileTransfers::download(const QString& url, const QString& path, Origin origin,
                                                         std::function<void(const QString& error)> done,
                                                         std::function<void(qint64, qint64)> progress) {
    const QString archived = m_archive->localPathForUrl(url);
    if (!archived.isEmpty() && QFile::exists(archived)) {
        copyLocalFileTo(archived, path, done);
        return {};
    }
    const QUrl u(url);
    if (u.isLocalFile()) {
        if (origin == Origin::Message && !isOwnLocalFile(u.toLocalFile(), url)) {
            done(QStringLiteral("unsupported_url"));
            return {};
        }
        copyLocalFileTo(u.toLocalFile(), path, done);
        return {};
    }
    if (!UrlPolicy::isWebUrl(u) || (origin == Origin::Message && !Offline::MediaArchive::isAllowedCdnUrl(u))) {
        done(QStringLiteral("unsupported_url"));
        return {};
    }
    auto out = std::make_unique<QSaveFile>(path);
    if (!out->open(QIODevice::WriteOnly)) {
        done(QStringLiteral("local_file_error"));
        return {};
    }
    const auto job = std::make_shared<Transfer>();
    job->owner = this;
    job->origin = origin;
    job->url = u;
    job->out = std::move(out);
    job->done = std::move(done);
    job->progress = std::move(progress);
    requestTransfer(job);
    return [weak = std::weak_ptr<Transfer>(job)]() {
        const std::shared_ptr<Transfer> running = weak.lock();
        if (!running || running->cancelled) return;
        running->cancelled = true;
        if (running->waiting) running->finish(kDownloadCancelled);
        else if (running->reply) running->reply->abort();
    };
}

void FileTransfers::requestTransfer(const std::shared_ptr<Transfer>& job) {
    startGuardedGet(
        [job](const QUrl& target) -> QNetworkReply* {
            if (!job->owner || job->cancelled) return nullptr;
            if (job->origin == Origin::Message && !Offline::MediaArchive::isAllowedRedirectHop(target)) return nullptr;
            QNetworkReply* reply = nullptr;
            if (!job->resuming || target != job->answered.url()) reply = job->owner->get(target);
            else if (job->manager) reply = job->manager->get(DownloadResume::requestFrom(job->answered, job->etag, job->received));
            job->reply = reply;
            return reply;
        },
        job->url, 0,
        [job](QNetworkReply* reply) { receiveTransfer(job, reply); },
        [job](const QString& error, QNetworkReply::NetworkError code) {
            resumeOrFail(job, error, DownloadResume::isTransient(code));
        });
}

void FileTransfers::receiveTransfer(const std::shared_ptr<Transfer>& job, QNetworkReply* reply) {
    const auto drop = [&job, reply](const QString& error) {
        reply->abort();
        reply->deleteLater();
        job->finish(error);
    };
    if (!job->owner || job->cancelled) {
        drop(kDownloadCancelled);
        return;
    }
    const DownloadResume::Head head = DownloadResume::headOf(*reply);
    const DownloadResume::Answer answer = job->resuming
        ? DownloadResume::answerOf(head, job->etag, job->received, job->total)
        : DownloadResume::Answer::Restart;
    if (answer == DownloadResume::Answer::Refuse) {
        drop(head.status >= 400 ? QStringLiteral("HTTP %1").arg(head.status) : kDownloadBroken);
        return;
    }
    if (answer == DownloadResume::Answer::Restart) {
        if (!job->rewind()) {
            drop(QStringLiteral("local_file_error"));
            return;
        }
        job->total = DownloadResume::announcedLength(head);
        job->etag = DownloadResume::resumableTag(head);
        job->answered = reply->request();
        job->manager = reply->manager();
        job->url = job->answered.url();
    }
    connect(reply, &QNetworkReply::readyRead, reply, [job, reply]() {
        const QByteArray chunk = reply->readAll();
        if (!job->out || job->writeFailed || job->write(chunk)) return;
        job->writeFailed = true;
        reply->abort();
    });
    connect(reply, &QNetworkReply::finished, reply, [job, reply]() {
        reply->deleteLater();
        if (!job->owner || job->cancelled) {
            job->finish(kDownloadCancelled);
            return;
        }
        if (!job->writeFailed && !job->write(reply->readAll())) job->writeFailed = true;
        if (job->writeFailed) {
            job->finish(QStringLiteral("local_file_error"));
            return;
        }
        if (reply->error() != QNetworkReply::NoError) {
            const int http = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            if (http >= 400) job->finish(QStringLiteral("HTTP %1").arg(http));
            else resumeOrFail(job, kDownloadBroken, DownloadResume::isTransient(reply->error()));
            return;
        }
        job->finish(job->total >= 0 && job->received != job->total ? kDownloadBroken : QString());
    });
}

void FileTransfers::resumeOrFail(const std::shared_ptr<Transfer>& job, const QString& error, bool transient) {
    if (!job->owner || job->cancelled) {
        job->finish(kDownloadCancelled);
        return;
    }
    if (!transient || job->etag.isEmpty() || job->received >= job->total || job->resumes >= DownloadResume::kMaxResumes) {
        job->finish(error);
        return;
    }
    job->waiting = true;
    const int delay = job->owner && job->owner->m_resumeDelayOverrideMs >= 0
                          ? job->owner->m_resumeDelayOverrideMs
                          : DownloadResume::delayMs(job->resumes);
    ++job->resumes;
    QTimer::singleShot(delay, job->owner.data(), [job]() {
        job->waiting = false;
        if (job->cancelled) return;
        job->resuming = true;
        requestTransfer(job);
    });
}

void FileTransfers::cancel(const QString& url) {
    const auto it = m_cancels.find(url);
    if (it == m_cancels.end()) return;
    const Canceller cancel = it.value();
    m_cancels.erase(it);
    if (cancel) cancel();
}

}

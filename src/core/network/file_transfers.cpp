#include "file_transfers.h"

#include "base/file_name_policy.h"
#include "fs/file_utils.h"
#include "guarded_network_access_manager.h"
#include "media/media_utils.h"
#include "offline/media_archive.h"
#include "base/app_settings.h"
#include "base/memory_tuning.h"
#include "platform/storage_manager.h"
#include "base/url_policy.h"
#include "views/file_state_views.h"
#include "zalo_client_internal.h"
#include "zalo_session.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QNetworkReply>
#include <QPointer>
#include <QSaveFile>
#include <QStandardPaths>
#include <QThreadPool>

#include <memory>
#include <utility>

namespace Zalos::Core::Network {

using namespace Detail;

namespace {

constexpr qint64 kMaxFetchBytes = 64LL * 1024 * 1024;
const QString kDownloadCancelled = QStringLiteral("cancelled");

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

void readLocalFileOffThread(const QPointer<FileTransfers>& guard, const QString& path, qint64 maxBytes,
                            std::function<void(const QByteArray&, const QString&)> done) {
    QThreadPool::globalInstance()->start([guard, path, maxBytes, done = std::move(done)]() {
        const Zalos::Core::ThreadHeapRelease heapRelease;
        QByteArray bytes;
        QString error;
        QFile f(path);
        if (!f.open(QIODevice::ReadOnly)) {
            error = QStringLiteral("local_file_error");
        } else if (f.size() > maxBytes) {
            error = QStringLiteral("file_too_large");
        } else {
            bytes = f.readAll();
        }
        QObject* app = QCoreApplication::instance();
        if (!app) return;
        QMetaObject::invokeMethod(app, [guard, done, bytes, error]() {
            if (guard) done(bytes, error);
        }, Qt::QueuedConnection);
    });
}

}

FileTransfers::FileTransfers(Hooks hooks, Offline::MediaArchive* archive, QObject* parent)
    : SessionService(hooks, parent), m_hooks(std::move(hooks)), m_archive(archive) {}

void FileTransfers::reset() {
    m_inFlight.clear();
    m_progress.clear();
    m_cancels.clear();
    resetStates();
}

QNetworkReply* FileTransfers::get(const QUrl& url) const {
    ZaloSession* s = m_hooks.network();
    return s ? s->getWithCookies(url, true) : nullptr;
}

void FileTransfers::fetchBytes(const QString& url, std::function<void(const QByteArray&, const QString&)> done) {
    const QUrl u(url);
    const QPointer<FileTransfers> guard(this);
    if (u.isLocalFile()) {
        readLocalFileOffThread(guard, u.toLocalFile(), kMaxFetchBytes, std::move(done));
        return;
    }
    const QString archivedLocal = m_archive->localPathForUrl(url);
    if (!archivedLocal.isEmpty()) {
        readLocalFileOffThread(guard, archivedLocal, kMaxFetchBytes,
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

void FileTransfers::open(const QString& url, const QString& fileName) {
    openRemote(url, fileName, t("File không còn tồn tại trên hệ thống", "The file no longer exists on the server"), true);
}

void FileTransfers::save(const QString& url, const QString& fileName) {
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
        size = present ? info.size() : 0;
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
    QDBusMessage msg = QDBusMessage::createMethodCall(QStringLiteral("org.freedesktop.FileManager1"),
                                                      QStringLiteral("/org/freedesktop/FileManager1"),
                                                      QStringLiteral("org.freedesktop.FileManager1"),
                                                      QStringLiteral("ShowItems"));
    msg << QStringList{QUrl::fromLocalFile(path).toString()} << QString();
    const QString dir = QFileInfo(path).absolutePath();
    auto* watcher = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(msg, 3000), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher, dir]() {
        watcher->deleteLater();
        if (QDBusPendingReply<>(*watcher).isError()) m_hooks.openLocal(dir);
    });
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
    auto out = std::make_shared<QSaveFile>(path);
    if (!out->open(QIODevice::WriteOnly)) {
        done(QStringLiteral("local_file_error"));
        return {};
    }
    auto writeFailed = std::make_shared<bool>(false);
    auto cancelled = std::make_shared<bool>(false);
    auto replyRef = std::make_shared<QPointer<QNetworkReply>>();
    QPointer<FileTransfers> guard(this);
    startGuardedGet(
        [guard, origin](const QUrl& target) -> QNetworkReply* {
            if (!guard) return nullptr;
            if (origin == Origin::Message && !Offline::MediaArchive::isAllowedCdnUrl(target)) return nullptr;
            return guard->get(target);
        },
        u, 0,
        [guard, out, writeFailed, cancelled, replyRef, done, progress](QNetworkReply* reply) {
            if (!guard) {
                reply->abort();
                reply->deleteLater();
                out->cancelWriting();
                return;
            }
            *replyRef = reply;
            if (*cancelled) {
                reply->abort();
                reply->deleteLater();
                out->cancelWriting();
                done(kDownloadCancelled);
                return;
            }
            if (progress) connect(reply, &QNetworkReply::downloadProgress, guard, progress);
            connect(reply, &QNetworkReply::readyRead, reply, [reply, out, writeFailed]() {
                const QByteArray chunk = reply->readAll();
                if (*writeFailed || chunk.isEmpty()) return;
                if (out->write(chunk) != chunk.size()) {
                    *writeFailed = true;
                    reply->abort();
                }
            });
            connect(reply, &QNetworkReply::finished, reply, [guard, reply, out, writeFailed, cancelled, done]() {
                reply->deleteLater();
                if (*cancelled) {
                    out->cancelWriting();
                    if (guard) done(kDownloadCancelled);
                    return;
                }
                if (!guard) {
                    out->cancelWriting();
                    return;
                }
                const QByteArray tail = reply->readAll();
                if (!*writeFailed && !tail.isEmpty() && out->write(tail) != tail.size()) *writeFailed = true;
                if (*writeFailed) {
                    out->cancelWriting();
                    done(QStringLiteral("local_file_error"));
                    return;
                }
                if (reply->error() != QNetworkReply::NoError) {
                    out->cancelWriting();
                    const int http = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
                    done(http > 0 ? QStringLiteral("HTTP %1").arg(http) : reply->errorString());
                    return;
                }
                done(out->commit() ? QString() : QStringLiteral("local_file_error"));
            });
        },
        [guard, out, cancelled, done](const QString& error, QNetworkReply::NetworkError) {
            out->cancelWriting();
            if (guard) done(*cancelled ? kDownloadCancelled : error);
        });
    return [cancelled, replyRef]() {
        if (*cancelled) return;
        *cancelled = true;
        if (*replyRef) (*replyRef)->abort();
    };
}

void FileTransfers::cancel(const QString& url) {
    const auto it = m_cancels.find(url);
    if (it == m_cancels.end()) return;
    const Canceller cancel = it.value();
    m_cancels.erase(it);
    if (cancel) cancel();
}

}

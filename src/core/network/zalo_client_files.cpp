#include "epoch_time.h"
#include "fs/file_utils.h"
#include "media/media_utils.h"
#include "models/text_fold.h"
#include "network/url_policy.h"
#include "network/zalo_api_client.h"
#include "offline/media_archive.h"
#include "platform/storage_manager.h"
#include "views/file_state_views.h"
#include <QClipboard>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QGuiApplication>
#include <QSaveFile>
#include "zalo_client_internal.h"
#include "bank_catalog.h"
#include "platform/app_settings.h"
#include "json_view.h"
#include "guarded_network_access_manager.h"
#include "file_name_policy.h"
#include "core/platform/memory_tuning.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QFile>
#include <QPointer>
#include <QImage>
#include <QImageReader>
#include <QThreadPool>
#include <QTimer>
#include <QUuid>

#include <functional>

namespace Zalos::Core::Network {

using namespace Detail;

namespace {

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

void readLocalFileOffThread(const QPointer<ZaloClient>& guard, const QString& path, qint64 maxBytes,
                            std::function<void(const QByteArray&, const QString&)> done) {
    QThreadPool::globalInstance()->start([guard, path, maxBytes, done = std::move(done)]() {
        const Zalos::Core::Platform::ThreadHeapRelease heapRelease;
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

void ZaloClient::fetchBytes(const QString& url, std::function<void(const QByteArray&, const QString&)> done) {
    constexpr qint64 kMaxFetchBytes = 64LL * 1024 * 1024;
    const QUrl u(url);
    const QPointer<ZaloClient> guard(this);
    if (u.isLocalFile()) {
        readLocalFileOffThread(guard, u.toLocalFile(), kMaxFetchBytes, std::move(done));
        return;
    }
    const QString archivedLocal = m_mediaArchive ? m_mediaArchive->localPathForUrl(url) : QString();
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

void ZaloClient::fetchRemoteBytes(const QUrl& u, std::function<void(const QByteArray&, const QString&)> done) {
    constexpr qint64 kMaxFetchBytes = 64LL * 1024 * 1024;
    if (!UrlPolicy::isWebUrl(u)) {
        done({}, QStringLiteral("unsupported_url"));
        return;
    }
    QPointer<ZaloClient> guard(this);
    startGuardedGet(
        [guard](const QUrl& target) -> QNetworkReply* {
            if (!guard || !guard->m_apiClient || !guard->m_apiClient->session()) return nullptr;
            return guard->m_apiClient->session()->getWithCookies(target, true);
        },
        u, 0,
        [guard, done, kMaxFetchBytes](QNetworkReply* reply) {
            if (!guard) {
                reply->abort();
                reply->deleteLater();
                return;
            }
            auto tooLarge = std::make_shared<bool>(false);
            connect(reply, &QNetworkReply::downloadProgress, reply, [reply, tooLarge, kMaxFetchBytes](qint64 received, qint64 total) {
                if (*tooLarge) return;
                if (received > kMaxFetchBytes || (total > 0 && total > kMaxFetchBytes)) {
                    *tooLarge = true;
                    reply->abort();
                }
            });
            connect(reply, &QNetworkReply::finished, reply, [guard, reply, tooLarge, kMaxFetchBytes, done]() {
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
        [guard, done](const QString& error) {
            if (guard) done({}, error);
        });
}

QString ZaloClient::suggestedMediaFileName(const QString& url) const {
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

namespace {

QString mediaSaveDirectory() {
    QString dir = QStandardPaths::writableLocation(QStandardPaths::PicturesLocation);
    if (dir.isEmpty() || !QDir(dir).exists()) dir = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
    if (dir.isEmpty()) dir = QDir::homePath();
    return dir;
}

}

QString ZaloClient::suggestedMediaSaveUrl(const QString& url) const {
    return QUrl::fromLocalFile(QDir(mediaSaveDirectory()).filePath(suggestedMediaFileName(url))).toString();
}

QString ZaloClient::suggestedPhotoFileName(const QString& url) const {
    const QFileInfo name(suggestedMediaFileName(url));
    if (name.suffix().compare(QLatin1String("jxl"), Qt::CaseInsensitive) != 0) return name.fileName();
    return name.completeBaseName() + QStringLiteral(".jpg");
}

QString ZaloClient::suggestedPhotoSaveUrl(const QString& url) const {
    return QUrl::fromLocalFile(QDir(mediaSaveDirectory()).filePath(suggestedPhotoFileName(url))).toString();
}

QString ZaloClient::editedMediaSaveUrl(const QString& url) const {
    return QUrl::fromLocalFile(Media::MediaUtils::availableTimestampedPath(
        mediaSaveDirectory(), suggestedPhotoFileName(url), QDateTime::currentDateTime())).toString();
}

QString ZaloClient::downloadFileUrl(const QString& fileName) const {
    return QUrl::fromLocalFile(QDir(downloadDirectory()).filePath(fileName)).toString();
}

QString ZaloClient::timestampedDownloadFileUrl(const QString& fileName) const {
    return QUrl::fromLocalFile(Media::MediaUtils::availableTimestampedPath(
        downloadDirectory(), fileName, QDateTime::currentDateTime())).toString();
}

QString ZaloClient::annotatedImageTempPath() const {
    QString base = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
    if (base.isEmpty()) base = QDir::tempPath();
    QDir().mkpath(base);
    return QDir(base).filePath(QStringLiteral("annotated-copy.png"));
}

QString ZaloClient::blankDrawingUrl(const QString& colorHex) const {
    QColor color(colorHex);
    if (!color.isValid()) color = Qt::white;
    QImage canvas(960, 640, QImage::Format_RGB32);
    canvas.fill(color);
    const QString path = doodleTempPath();
    if (!canvas.save(path, "PNG")) return {};
    return QUrl::fromLocalFile(path).toString();
}

void ZaloClient::cropDrawingBackground(const QString& sourceUrl, qreal x, qreal y, qreal w, qreal h) {
    constexpr qint64 kMaxSourcePixels = 40000000;
    const QUrl source(sourceUrl);
    const QString path = source.isLocalFile() ? source.toLocalFile() : sourceUrl;
    if (path.isEmpty() || !(w > 0) || !(h > 0)) {
        emit notice(L("Không đọc được ảnh nền đã chọn.", "Couldn't read the selected background picture."));
        return;
    }
    const QString dest = doodleTempPath();
    QPointer<ZaloClient> self(this);
    runOffThread([path, dest, x, y, w, h]() {
        QImageReader reader(path);
        reader.setAutoTransform(true);
        const QSize size = reader.size();
        if (!size.isValid() || qint64(size.width()) * size.height() > kMaxSourcePixels) return false;
        const QImage source = reader.read();
        if (source.isNull()) return false;
        const QRect rect = QRect(qRound(x * source.width()), qRound(y * source.height()),
                                 qRound(w * source.width()), qRound(h * source.height()))
                               .intersected(source.rect());
        if (rect.isEmpty()) return false;
        const QImage canvas = source.copy(rect).scaled(960, 640, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
        return canvas.save(dest, "PNG");
    }, [self, dest](bool ok) {
        if (!self) return;
        if (!ok) {
            emit self->notice(self->L("Không dùng được ảnh nền này.", "Couldn't use this background picture."));
            return;
        }
        emit self->drawingBackgroundReady(QUrl::fromLocalFile(dest).toString());
    });
}

QString ZaloClient::doodleTempPath() const {
    const QString dir = Platform::StorageManager::privateTempDir();
    QDir().mkpath(dir);
    return QDir(dir).filePath(QStringLiteral("doodle-%1.png").arg(QUuid::createUuid().toString(QUuid::WithoutBraces)));
}

void ZaloClient::saveMediaTo(const QString& url, const QString& destinationFileUrl) {
    const QString dest = QUrl(destinationFileUrl).isLocalFile() ? QUrl(destinationFileUrl).toLocalFile() : destinationFileUrl;
    if (url.isEmpty() || dest.isEmpty()) {
        emit notice(L("Không lưu được tệp đa phương tiện", "Couldn't save the media file"));
        return;
    }
    downloadToFile(url, dest, DownloadOrigin::Message, [this, dest](const QString& error) {
        if (!error.isEmpty()) {
            emit notice(L("Không lưu được tệp đa phương tiện", "Couldn't save the media file")
                        + (error.isEmpty() ? QString() : QStringLiteral(" (%1)").arg(friendlyError(error))));
            return;
        }
        emit notice(L("Đã lưu vào ", "Saved to ") + dest);
    });
}

void ZaloClient::exportPhoto(const QString& url, const QString& path, std::function<void(const PhotoExport&)> done) {
    const QPointer<ZaloClient> guard(this);
    const auto saveOriginal = [guard, url, path, done]() {
        if (!guard) return;
        guard->downloadToFile(url, path, DownloadOrigin::Message, [path, done](const QString& error) {
            if (!error.isEmpty()) {
                done(PhotoExport{error, QString(), false});
                return;
            }
            auto finalPath = std::make_shared<QString>(path);
            runOffThread(
                [path, finalPath]() {
                    const Zalos::Core::Platform::ThreadHeapRelease heapRelease;
                    *finalPath = Media::MediaUtils::matchPhotoToSuffix(path);
                    return true;
                },
                [path, finalPath, done](bool) { done(PhotoExport{QString(), *finalPath, *finalPath != path}); });
        });
    };
    const QString suffix = QFileInfo(path).suffix().toLower();
    const bool wantsJpeg = suffix == QLatin1String("jpg") || suffix == QLatin1String("jpeg");
    const QString jpegUrl = wantsJpeg ? UrlPolicy::jpegVariant(url) : QString();
    if (jpegUrl.isEmpty()) {
        saveOriginal();
        return;
    }
    downloadToFile(jpegUrl, path, DownloadOrigin::Message, [path, done, saveOriginal](const QString& error) {
        if (error.isEmpty()) {
            if (Media::MediaUtils::imageFormatOf(path) == "jpeg") {
                done(PhotoExport{QString(), path, false});
                return;
            }
            QFile::remove(path);
        }
        saveOriginal();
    });
}

void ZaloClient::savePhotoTo(const QString& url, const QString& destinationFileUrl) {
    QString dest = QUrl(destinationFileUrl).isLocalFile() ? QUrl(destinationFileUrl).toLocalFile() : destinationFileUrl;
    if (url.isEmpty() || dest.isEmpty()) {
        emit notice(L("Không lưu được ảnh", "Couldn't save the picture"));
        return;
    }
    const QFileInfo info(dest);
    if (info.suffix().isEmpty()) {
        dest = Fs::FileUtils::uniqueFilePath(info.absolutePath(),
                                             info.fileName() + QLatin1Char('.') + QFileInfo(suggestedPhotoFileName(url)).suffix());
    }
    const QPointer<ZaloClient> guard(this);
    exportPhoto(url, dest, [guard](const PhotoExport& result) {
        if (!guard) return;
        if (!result.error.isEmpty()) {
            emit guard->notice(guard->L("Không lưu được ảnh", "Couldn't save the picture")
                               + QStringLiteral(" (%1)").arg(guard->friendlyError(result.error)));
            return;
        }
        emit guard->notice((result.keptOriginal
                                ? guard->L("Không đổi được định dạng, đã lưu ảnh gốc vào ",
                                           "Couldn't convert the picture, saved the original to ")
                                : guard->L("Đã lưu vào ", "Saved to "))
                           + result.path);
    });
}

struct ZaloClient::MediaBatch {
    struct Item {
        QString url;
        bool isVideo{false};
    };
    QList<Item> items;
    QString dir;
    int next{0};
    int saved{0};
    int keptOriginal{0};
    bool hasVideo{false};
    QString lastError;
};

void ZaloClient::saveAlbum(const QString& msgId) {
    QVariantList items;
    for (const QString& url : m_messageModel->albumUrls(msgId)) items.append(QVariantMap{{QStringLiteral("url"), url}});
    saveMediaBatch(items);
}

void ZaloClient::saveMediaBatch(const QVariantList& items) {
    auto batch = std::make_shared<MediaBatch>();
    for (const QVariant& entry : items) {
        const QVariantMap map = entry.toMap();
        const QString url = map.value(QStringLiteral("url")).toString();
        if (url.isEmpty()) continue;
        const bool isVideo = map.value(QStringLiteral("isVideo")).toBool();
        batch->items.append({url, isVideo});
        batch->hasVideo = batch->hasVideo || isVideo;
    }
    if (batch->items.isEmpty()) return;
    if (m_mediaBatchActive) {
        emit notice(L("Đang lưu ảnh, vui lòng chờ...", "Pictures are still being saved..."));
        return;
    }
    QString label = FileNamePolicy::sanitize(Models::leftWhole(m_currentConvName, 60));
    while (label.startsWith(QLatin1Char('.'))) label.remove(0, 1);
    if (label.isEmpty()) label = QStringLiteral("Zalo");
    const QString root = downloadDirectory();
    const QString name = label + QLatin1Char(' ') + QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HHmmss"));
    QString dir = QDir(root).filePath(name);
    for (int n = 2; QFileInfo::exists(dir); ++n) dir = QDir(root).filePath(QStringLiteral("%1 (%2)").arg(name, QString::number(n)));
    if (!QDir().mkpath(dir)) {
        emit notice(L("Không tạo được thư mục lưu ảnh", "Couldn't create a folder for the pictures"));
        return;
    }
    batch->dir = dir;
    m_mediaBatchActive = true;
    emit notice(L("Đang lưu ", "Saving ") + QString::number(batch->items.size())
                + (batch->hasVideo ? L(" mục...", " items...") : L(" ảnh...", " pictures...")));
    runMediaBatch(batch);
}

void ZaloClient::runMediaBatch(const std::shared_ptr<MediaBatch>& batch) {
    if (batch->next >= batch->items.size()) {
        m_mediaBatchActive = false;
        finishMediaBatch(*batch);
        return;
    }
    const MediaBatch::Item item = batch->items.at(batch->next++);
    const int digits = qMax(2, int(QString::number(batch->items.size()).size()));
    QString suffix = QFileInfo(item.isVideo ? suggestedMediaFileName(item.url) : suggestedPhotoFileName(item.url)).suffix().toLower();
    if (item.isVideo && !FileNamePolicy::isVideoExt(suffix)) suffix = QStringLiteral("mp4");
    if (!item.isVideo && !FileNamePolicy::isImageExt(suffix)) suffix = QStringLiteral("jpg");
    const QString path = QDir(batch->dir).filePath(
        QStringLiteral("%1.%2").arg(QString::number(batch->next).rightJustified(digits, QLatin1Char('0')), suffix));
    const QPointer<ZaloClient> guard(this);
    const auto finished = [guard, batch](const PhotoExport& result) {
        if (!guard) return;
        if (result.error.isEmpty()) {
            ++batch->saved;
            if (result.keptOriginal) ++batch->keptOriginal;
        } else {
            batch->lastError = result.error;
        }
        QTimer::singleShot(0, guard.data(), [guard, batch]() {
            if (guard) guard->runMediaBatch(batch);
        });
    };
    if (!item.isVideo) {
        exportPhoto(item.url, path, finished);
        return;
    }
    downloadToFile(item.url, path, DownloadOrigin::Message,
                   [path, finished](const QString& error) { finished(PhotoExport{error, path, false}); });
}

void ZaloClient::finishMediaBatch(const MediaBatch& batch) {
    if (batch.saved == 0) {
        QDir().rmdir(batch.dir);
        emit notice((batch.hasVideo ? L("Không lưu được mục nào", "Couldn't save any item")
                                    : L("Không lưu được ảnh nào", "Couldn't save any picture"))
                    + QStringLiteral(" (%1)").arg(friendlyError(batch.lastError)));
        return;
    }
    const int total = int(batch.items.size());
    const QString count = batch.saved == total ? QString::number(total)
                                               : QStringLiteral("%1/%2").arg(QString::number(batch.saved), QString::number(total));
    QString text = L("Đã lưu ", "Saved ") + count
                   + (batch.hasVideo ? L(" mục vào ", total == 1 ? " item to " : " items to ")
                                     : L(" ảnh vào ", total == 1 ? " picture to " : " pictures to "))
                   + batch.dir;
    if (batch.keptOriginal > 0) {
        text += QStringLiteral(" (")
                + L("giữ định dạng gốc: ", "kept in the original format: ") + QString::number(batch.keptOriginal)
                + QLatin1Char(')');
    }
    emit notice(text);
}

void ZaloClient::copyImage(const QString& url) {
    const QPointer<ZaloClient> guard(this);
    fetchBytes(url, [guard](const QByteArray& data, const QString& error) {
        if (!error.isEmpty() || !Media::MediaUtils::isAllowedImageBytes(data)) {
            if (guard) emit guard->notice(guard->L("Không sao chép được ảnh.", "Couldn't copy the picture."));
            return;
        }
        QThreadPool::globalInstance()->start([guard, data]() {
            const Zalos::Core::Platform::ThreadHeapRelease heapRelease;
            QImage image;
            image.loadFromData(data);
            QObject* app = QCoreApplication::instance();
            if (!app) return;
            QMetaObject::invokeMethod(app, [guard, image]() {
                if (!guard) return;
                if (image.isNull()) {
                    emit guard->notice(guard->L("Không sao chép được ảnh.", "Couldn't copy the picture."));
                    return;
                }
                QGuiApplication::clipboard()->setImage(image);
                emit guard->notice(guard->L("Đã sao chép ảnh.", "Picture copied."));
            }, Qt::QueuedConnection);
        });
    });
}

void ZaloClient::openFileMessage(const QString& url, const QString& fileName) {
    openRemoteFile(url, fileName, L("File không còn tồn tại trên hệ thống", "The file no longer exists on the server"), true);
}

void ZaloClient::downloadFileMessage(const QString& url, const QString& fileName) {
    openRemoteFile(url, fileName, L("File không còn tồn tại trên hệ thống", "The file no longer exists on the server"), false);
}

bool ZaloClient::isVideoFileName(const QString& nameOrUrl) {
    return FileNamePolicy::isVideoName(nameOrUrl) || FileNamePolicy::isVideoName(QUrl(nameOrUrl).path());
}

void ZaloClient::prepareVideoPlayback(const QString& url) {
    if (url.isEmpty()) {
        emit videoPlaybackReady(url, QString(), QStringLiteral("empty_url"));
        return;
    }
    const QUrl parsed(url);
    if (parsed.isLocalFile() || (!parsed.scheme().startsWith(QLatin1String("http"), Qt::CaseInsensitive) && QFileInfo::exists(url))) {
        const QString localPath = parsed.isLocalFile() ? parsed.toLocalFile() : url;
        if (QFileInfo::exists(localPath)) {
            emit videoPlaybackReady(url, QUrl::fromLocalFile(localPath).toString(), QString());
        } else {
            emit videoPlaybackReady(url, QString(), QStringLiteral("local_file_missing"));
        }
        return;
    }
    const QString archivedVideo = m_mediaArchive ? m_mediaArchive->localPathForUrl(url) : QString();
    if (!archivedVideo.isEmpty() && QFileInfo::exists(archivedVideo)) {
        emit videoPlaybackReady(url, QUrl::fromLocalFile(archivedVideo).toString(), QString());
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
        emit videoPlaybackReady(url, QUrl::fromLocalFile(cachePath).toString(), QString());
        return;
    }
    const QString key = QStringLiteral("video:") + hash;
    if (m_downloadsInFlight.contains(key)) return;
    m_downloadsInFlight.insert(key);
    downloadToFile(url, cachePath, DownloadOrigin::Message, [this, url, cachePath, key](const QString& error) {
        m_downloadsInFlight.remove(key);
        if (!error.isEmpty()) {
            emit videoPlaybackReady(url, QString(), error);
            return;
        }
        emit videoPlaybackReady(url, QUrl::fromLocalFile(cachePath).toString(), QString());
    });
}

bool ZaloClient::isGoneError(const QString& error) {
    return error == QLatin1String("HTTP 403") || error == QLatin1String("HTTP 404") || error == QLatin1String("HTTP 410");
}

void ZaloClient::openRemoteFile(const QString& url, const QString& fileName, const QString& goneText, bool openAfter) {
    if (url.isEmpty()) {
        emit notice(L("Tệp này không còn đường dẫn tải.", "This file has no download link."));
        return;
    }
    const QString key = downloadIndexKeyOf(url);
    const QString known = knownDownloadPath(key);
    if (!known.isEmpty() && QFileInfo::exists(known)) {
        if (openAfter) {
            openLocalFile(known);
        } else {
            emit notice(L("Tệp đã có tại ", "File is already saved at ") + known);
        }
        return;
    }
    const QString archivedFile = m_mediaArchive ? m_mediaArchive->localPathForUrl(url) : QString();
    const bool hasArchived = !archivedFile.isEmpty() && QFileInfo::exists(archivedFile);
    if (hasArchived && openAfter) {
        openLocalFile(archivedFile);
        return;
    }
    const auto startDownload = [this, url, fileName, goneText, openAfter, key]() {
        if (m_downloadsInFlight.contains(key)) {
            emit notice(L("Tệp đang được tải, vui lòng chờ...", "The file is still downloading..."));
            return;
        }
        const QString dir = downloadDirectory();
        QDir().mkpath(dir);
        QString safe = QFileInfo(fileName).fileName();
        if (safe.isEmpty()) safe = suggestedMediaFileName(url);
        const QString path = Fs::FileUtils::uniqueFilePath(dir, safe);
        m_downloadsInFlight.insert(key);
        m_downloadProgress.insert(url, 0.0);
        refreshFileState(url, false);
        emit notice(L("Đang tải ", "Downloading ") + QFileInfo(path).fileName() + "...");
        const DownloadCanceller canceller = downloadToFile(url, path, DownloadOrigin::Message, [this, url, path, key, goneText, openAfter](const QString& error) {
            m_downloadsInFlight.remove(key);
            m_downloadProgress.remove(url);
            m_downloadCancels.remove(url);
            refreshFileState(url, true);
            if (error == kDownloadCancelled) {
                emit notice(L("Đã hủy tải tệp", "Download cancelled"));
                return;
            }
            if (isGoneError(error)) {
                emit notice(goneText);
                return;
            }
            if (!error.isEmpty()) {
                emit notice(L("Tải tệp thất bại", "Download failed") + " (" + friendlyError(error) + ")");
                return;
            }
            rememberDownload(key, path);
            refreshFileState(url, true);
            emit notice(L("Đã tải về ", "Downloaded to ") + path);
            if (openAfter) openLocalFile(path);
        }, [this, url](qint64 received, qint64 total) {
            if (total <= 0) return;
            const double ratio = qBound(0.0, double(received) / double(total), 1.0);
            if (int(ratio * 20) == int(m_downloadProgress.value(url, -1.0) * 20)) return;
            m_downloadProgress.insert(url, ratio);
            refreshFileState(url, false);
        });
        if (canceller && m_downloadsInFlight.contains(key)) m_downloadCancels.insert(url, canceller);
    };
    if (!hasArchived) {
        startDownload();
        return;
    }
    if (m_downloadsInFlight.contains(key)) {
        emit notice(L("Tệp đang được tải, vui lòng chờ...", "The file is still downloading..."));
        return;
    }
    const QString dir = downloadDirectory();
    QDir().mkpath(dir);
    QString safe = QFileInfo(fileName).fileName();
    if (safe.isEmpty()) safe = suggestedMediaFileName(url);
    const QString destPath = Fs::FileUtils::uniqueFilePath(dir, safe);
    m_downloadsInFlight.insert(key);
    QPointer<ZaloClient> self(this);
    runOffThread([archivedFile, destPath]() { return QFile::copy(archivedFile, destPath); },
                 [self, url, key, destPath, startDownload](bool copied) {
                     if (!self) return;
                     self->m_downloadsInFlight.remove(key);
                     if (!copied) {
                         startDownload();
                         return;
                     }
                     self->rememberDownload(key, destPath);
                     self->refreshFileState(url, true);
                     emit self->notice(self->L("Đã tải về ", "Downloaded to ") + destPath);
                 });
}

Zalos::Core::Views::FileStateView* ZaloClient::fileStateView(const QString& url) {
    const auto found = m_fileStateViews.constFind(url);
    if (found != m_fileStateViews.constEnd()) {
        if (m_staleFileStates.remove(url)) applyFileState(found.value(), true);
        return found.value();
    }
    auto* view = new Views::FileStateView(url, downloadIndexKeyOf(url), this);
    m_fileStateViews.insert(url, view);
    applyFileState(view, true);
    return view;
}

void ZaloClient::applyFileState(Views::FileStateView* view, bool recheckPath) {
    const auto progress = m_downloadProgress.constFind(view->url());
    const bool downloading = progress != m_downloadProgress.constEnd();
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

void ZaloClient::refreshFileState(const QString& url, bool recheckPath) {
    const auto found = m_fileStateViews.constFind(url);
    if (found == m_fileStateViews.constEnd()) return;
    const bool stale = m_staleFileStates.remove(url);
    applyFileState(found.value(), recheckPath || stale);
}

void ZaloClient::resetFileStates() {
    m_staleFileStates.clear();
    m_staleFileStates.reserve(m_fileStateViews.size());
    for (auto it = m_fileStateViews.cbegin(); it != m_fileStateViews.cend(); ++it) {
        it.value()->apply(false, 0.0, QString(), 0);
        m_staleFileStates.insert(it.key());
    }
}

void ZaloClient::ensureDownloadIndex() const {
    if (m_downloadIndexLoaded) return;
    m_downloadIndexLoaded = true;
    Platform::AppSettings::Scope settings(QStringLiteral("downloadIndex"));
    for (const QString& name : settings.childKeys()) {
        const QString path = settings.value(name).toString();
        if (!path.isEmpty() && QFileInfo::exists(path)) m_downloadIndex.insert(QStringLiteral("downloadIndex/") + name, path);
        else settings.remove(name);
    }
}

QString ZaloClient::knownDownloadPath(const QString& key) const {
    ensureDownloadIndex();
    return m_downloadIndex.value(key);
}

void ZaloClient::rememberDownload(const QString& key, const QString& path) {
    ensureDownloadIndex();
    m_downloadIndex.insert(key, path);
    Platform::AppSettings::setValue(key, path);
}

QString ZaloClient::downloadDirectory() const {
    const QString chosen = Platform::AppSettings::value(QStringLiteral("settings/downloadDir")).toString();
    if (!chosen.isEmpty() && QFileInfo(chosen).isDir()) return chosen;
    return QDir(QStandardPaths::writableLocation(QStandardPaths::DownloadLocation)).filePath("Zalos");
}

void ZaloClient::setDownloadDirectory(const QString& urlOrPath) {
    const QUrl u(urlOrPath);
    const QString path = u.isLocalFile() ? u.toLocalFile() : urlOrPath;
    Platform::AppSettings::Scope settings;
    if (path.isEmpty()) settings.remove(QStringLiteral("settings/downloadDir"));
    else if (QFileInfo(path).isDir()) settings.setValue(QStringLiteral("settings/downloadDir"), path);
    else return;
    emit settingsChanged();
}

void ZaloClient::revealFile(const QString& path) {
    if (path.isEmpty() || !QFileInfo::exists(path)) {
        emit notice(L("Không tìm thấy tệp trên máy.", "The file wasn't found on this computer."));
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
        if (QDBusPendingReply<>(*watcher).isError()) openLocalFile(dir);
    });
}

bool ZaloClient::pathWithinRoots(const QString& path, const QStringList& roots) {
    const QString file = QFileInfo(path).canonicalFilePath();
    if (file.isEmpty()) return false;
    for (const QString& root : roots) {
        const QString base = QFileInfo(root).canonicalFilePath();
        if (!base.isEmpty() && file.startsWith(base + QLatin1Char('/'))) return true;
    }
    return false;
}

bool ZaloClient::isOwnLocalFile(const QString& path, const QString& url) const {
    const QStringList roots{
        m_mediaArchive ? m_mediaArchive->accountDirectory() : QString(),
        Platform::StorageManager::privateTempDir(),
        QStandardPaths::writableLocation(QStandardPaths::CacheLocation),
    };
    return pathWithinRoots(path, roots) || (m_messageModel && m_messageModel->hasLocalEchoMediaUrl(url));
}

ZaloClient::DownloadCanceller ZaloClient::downloadToFile(const QString& url, const QString& path, DownloadOrigin origin,
                                                         std::function<void(const QString& error)> done,
                                                         std::function<void(qint64, qint64)> progress) {
    if (m_mediaArchive) {
        const QString archived = m_mediaArchive->localPathForUrl(url);
        if (!archived.isEmpty() && QFile::exists(archived)) {
            copyLocalFileTo(archived, path, done);
            return {};
        }
    }
    const QUrl u(url);
    if (u.isLocalFile()) {
        if (origin == DownloadOrigin::Message && !isOwnLocalFile(u.toLocalFile(), url)) {
            done(QStringLiteral("unsupported_url"));
            return {};
        }
        copyLocalFileTo(u.toLocalFile(), path, done);
        return {};
    }
    if (!UrlPolicy::isWebUrl(u) || (origin == DownloadOrigin::Message && !Offline::MediaArchive::isAllowedCdnUrl(u))) {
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
    QPointer<ZaloClient> guard(this);
    startGuardedGet(
        [guard, origin](const QUrl& target) -> QNetworkReply* {
            if (!guard || !guard->m_apiClient || !guard->m_apiClient->session()) return nullptr;
            if (origin == DownloadOrigin::Message && !Offline::MediaArchive::isAllowedCdnUrl(target)) return nullptr;
            return guard->m_apiClient->session()->getWithCookies(target, true);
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
        [guard, out, cancelled, done](const QString& error) {
            out->cancelWriting();
            if (guard) done(*cancelled ? kDownloadCancelled : error);
        });
    return [cancelled, replyRef]() {
        if (*cancelled) return;
        *cancelled = true;
        if (*replyRef) (*replyRef)->abort();
    };
}

void ZaloClient::cancelFileDownload(const QString& url) {
    const auto it = m_downloadCancels.find(url);
    if (it == m_downloadCancels.end()) return;
    const DownloadCanceller cancel = it.value();
    m_downloadCancels.erase(it);
    if (cancel) cancel();
}

}

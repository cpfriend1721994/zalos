#include "avatar_image_provider.h"
#include "avatar_image_ops.h"

#include "base/image_failures.h"
#include "base/memory_tuning.h"
#include "base/timeouts.h"
#include "media/media_utils.h"
#include "network/guarded_network_access_manager.h"

#include <QDateTime>
#include <QFileInfo>

#include <QBuffer>
#include <QCache>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QImageReader>
#include <QMutex>
#include <QMutexLocker>
#include <QHash>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPointer>
#include <QSaveFile>
#include <QStandardPaths>
#include <QThread>
#include <QCoreApplication>
#include <QThreadPool>
#include <QTimer>
#include <QUrl>

#include <atomic>
#include <functional>
#include <memory>

namespace Zalos::Core::Platform {

namespace {

constexpr int kDefaultDiameter = 96;
constexpr int kDefaultCoverWidth = 0;
constexpr int kMaxAvatarCacheKiB = 3 * 1024;
constexpr int kMaxMediaCacheKiB = 4 * 1024;
constexpr int kMaxCachedMediaImageKiB = 4 * 1024;
constexpr int kMinConvertedDepth = 24;
constexpr int kRetryDelayMs = 750;
constexpr qint64 kTouchIntervalSecs = 24 * 3600;
constexpr qint64 kMaxAvatarBytes = 32LL * 1024 * 1024;

QMutex s_memCacheMutex;
QCache<QString, QImage> s_avatarMemCache(kMaxAvatarCacheKiB);
QCache<QString, QImage> s_mediaMemCache(kMaxMediaCacheKiB);

bool isTransientFetchError(QNetworkReply::NetworkError error, int httpStatus) {
    if (httpStatus > 0) return httpStatus == 408 || httpStatus == 429 || httpStatus >= 500;
    const int code = static_cast<int>(error);
    return (code >= 1 && code < 200) || (code >= 400 && code < 500);
}
const QString kMapTileBase = QStringLiteral("https://tile.openstreetmap.org/");
const QString kMapTileMirrorBase = QStringLiteral("https://tile.openstreetmap.de/");
bool s_mapMirrorFirst = false;
AvatarImageProvider::GuardedGet s_guardedGet = &Zalos::Core::Network::startGuardedGet;

QMutex s_localMediaMutex;
std::function<QString(const QString&)> s_localMediaResolver;

QNetworkAccessManager* sharedNam() {
    static QPointer<QNetworkAccessManager> s_nam;
    if (!s_nam) {
        s_nam = new Network::SafeNetworkAccessManager(QCoreApplication::instance());
        s_nam->setTransferTimeout(Zalos::Core::Timeouts::kAvatarTransferMs);
    }
    return s_nam;
}

struct RoundSpec {
    int radius{0};
    bool topOnly{false};
    bool crop{true};
    QSize boxSize;
    int blur{0};
    QRgb tint{0};
    int tintContrast{0};
};

QString parseRoundId(const QString& id, bool circular, RoundSpec* out) {
    if (out) *out = {};
    if (circular || !id.startsWith(QLatin1String("rr:"))) return id;
    const int slash = id.indexOf(QLatin1Char('/'));
    if (slash <= 3) return id;
    const QStringList parts = id.mid(3, slash - 3).split(QLatin1Char(':'));
    if (parts.size() != 4 && parts.size() != 5 && parts.size() != 7) return id;
    bool okR = false;
    const int r = parts[0].toInt(&okR);
    const int topOnly = parts[1].toInt();
    const int crop = parts[2].toInt();
    const int xPos = parts[3].indexOf(QLatin1Char('x'));
    if (!okR || xPos <= 0) return id;
    bool okW = false, okH = false;
    const int bw = parts[3].left(xPos).toInt(&okW);
    const int bh = parts[3].mid(xPos + 1).toInt(&okH);
    if (!okW || !okH) return id;
    bool okB = true;
    const int blur = parts.size() >= 5 ? parts[4].toInt(&okB) : 0;
    if (!okB) return id;
    bool okT = true;
    const QRgb tint = parts.size() == 7 ? QRgb(parts[5].toUInt(&okT, 16)) : QRgb(0);
    if (!okT) return id;
    bool okC = true;
    const int tintContrast = parts.size() == 7 ? parts[6].toInt(&okC) : 0;
    if (!okC) return id;
    if (out) {
        out->radius = qBound(0, r, 256);
        out->topOnly = topOnly != 0;
        out->crop = crop != 0;
        out->boxSize = QSize(qBound(0, bw, 4096), qBound(0, bh, 4096));
        out->blur = qBound(0, blur, 64);
        out->tint = tint;
        out->tintContrast = qBound(0, tintContrast, 210);
    }
    return id.mid(slash + 1);
}

QImage decodeMediaScaled(QIODevice* device, const QSize& targetSize, bool circular, const RoundSpec& round, QString* errorOut) {
    if (!circular && round.radius > 0 && round.crop && round.boxSize.width() > 0 && round.boxSize.height() > 0) {
        const int maxW = qMin(targetSize.width() > 0 ? targetSize.width() : 2048, 2048);
        const int maxH = qMin(targetSize.height() > 0 ? targetSize.height() : (targetSize.width() > 0 ? qMax(targetSize.width() * 4, 2048) : 2048), 2048);
        const QSize outSize = round.boxSize.scaled(maxW, maxH, Qt::KeepAspectRatio);
        QSize eff(qMax(8, outSize.width()), qMax(8, outSize.height()));
        QImageReader probe(device);
        probe.setAutoTransform(true);
        const QSize orig = probe.size();
        device->seek(0);
        if (orig.isValid() && orig.width() > 0 && orig.height() > 0) {
            const QSize expanded = orig.scaled(eff, Qt::KeepAspectRatioByExpanding);
            return AvatarImageProvider::decodeScaled(device, expanded, false, errorOut);
        }
    }
    return AvatarImageProvider::decodeScaled(device, targetSize, circular, errorOut);
}

class AvatarResponse : public QQuickImageResponse {
public:
    struct State {
        QMutex mutex;
        AvatarResponse* response{nullptr};
        QImage image;
        QString error;
        int diameter{0};
        QSize targetSize;
        bool circular{false};
        RoundSpec round;
        QString memKey;
        bool cancelled{false};
    };

    AvatarResponse(const QString& id, const QSize& requestedSize, bool circular)
        : m_circular(circular),
          m_diameter(requestedSize.isValid() && requestedSize.width() > 0
                         ? requestedSize.width()
                         : (circular ? kDefaultDiameter : kDefaultCoverWidth)),
          m_targetSize(requestedSize.width() > 0 ? requestedSize.width() : (circular ? kDefaultDiameter : kDefaultCoverWidth),
                       requestedSize.height() > 0 ? requestedSize.height() : 0) {
        const QString rawId = parseRoundId(id, circular, &m_round);
        const QUrl url(QUrl::fromPercentEncoding(rawId.toUtf8()));
        const QString hashHex = AvatarImageProvider::cacheKey(url);
        m_memKey = hashHex + (circular ? QLatin1Char('@') + QString::number(m_diameter)
                                       : QLatin1Char('#') + QString::number(m_targetSize.width()) + QLatin1Char('x') + QString::number(m_targetSize.height()));
        if (!circular && m_round.radius > 0) {
            m_memKey += QStringLiteral(":r%1%2%3%4x%5")
                            .arg(m_round.radius)
                            .arg(m_round.topOnly ? QLatin1Char('t') : QLatin1Char('a'))
                            .arg(m_round.crop ? QLatin1Char('c') : QLatin1Char('f'))
                            .arg(m_round.boxSize.width())
                            .arg(m_round.boxSize.height());
            if (m_round.blur > 0) m_memKey += QStringLiteral(":b%1").arg(m_round.blur);
            if (qAlpha(m_round.tint) > 0) {
                m_memKey += QStringLiteral(":t%1%2").arg(m_round.tint, 8, 16, QLatin1Char('0'))
                                .arg(m_round.tintContrast);
            }
        }
        m_state = std::make_shared<State>();
        m_state->response = this;
        m_state->diameter = m_diameter;
        m_state->targetSize = m_targetSize;
        m_state->circular = m_circular;
        m_state->round = m_round;
        m_state->memKey = m_memKey;

        QImage memCached;
        if (AvatarImageProvider::lookupMemCache(m_memKey, &memCached)) {
            m_state->image = memCached;
            QMetaObject::invokeMethod(this, &QQuickImageResponse::finished, Qt::QueuedConnection);
            return;
        }

        const QString cachePath = AvatarImageProvider::cacheDirectory() + "/" + hashHex;
        const QSize targetSize = m_targetSize;
        const bool circularFlag = m_circular;
        const RoundSpec roundSpec = m_round;
        const QString memKey = m_memKey;
        const QString urlStr = url.toString();
        const std::weak_ptr<State> weak = m_state;
        startDecode([weak, url, urlStr, cachePath, targetSize, circularFlag, roundSpec, memKey]() {
            const auto s = weak.lock();
            if (!s) return;
            {
                QMutexLocker locker(&s->mutex);
                if (s->cancelled || !s->response) return;
            }
            QString directPath;
            if (url.isLocalFile()) {
                directPath = url.toLocalFile();
            } else if (url.scheme() == QLatin1String("qrc")) {
                directPath = QLatin1Char(':') + url.path();
            } else if (!circularFlag && url.scheme().startsWith(QLatin1String("http"), Qt::CaseInsensitive)) {
                directPath = AvatarImageProvider::resolveLocalMedia(urlStr);
            }
            if (!directPath.isEmpty()) {
                QImage shaped;
                QString error;
                if (!AvatarImageProvider::lookupMemCache(memKey, &shaped)) {
                    QFile file(directPath);
                    if (!file.open(QIODevice::ReadOnly)) {
                        error = QStringLiteral("cannot read %1").arg(directPath);
                    } else {
                        QString decodeErr;
                        const QImage decoded = decodeMediaScaled(&file, targetSize, circularFlag, roundSpec, &decodeErr);
                        shaped = shape(decoded, targetSize, circularFlag, roundSpec);
                        if (!shaped.isNull()) AvatarImageProvider::insertMemCache(memKey, shaped);
                        else {
                            if (decodeErr == QLatin1String("image too large")) ImageFailures::markTooLarge(urlStr);
                            error = decodeErr.isEmpty() ? QStringLiteral("not a decodable image") : decodeErr;
                        }
                    }
                }
                if (shaped.isNull()) failState(s, error);
                else deliverState(s, shaped);
                return;
            }
            if (QFileInfo::exists(cachePath)) {
                QImage shaped;
                QString decodeErr;
                if (!AvatarImageProvider::lookupMemCache(memKey, &shaped)) {
                    QFile cachedFile(cachePath);
                    if (cachedFile.open(QIODevice::ReadOnly)) {
                        const QImage decoded = decodeMediaScaled(&cachedFile, targetSize, circularFlag, roundSpec, &decodeErr);
                        cachedFile.close();
                        shaped = shape(decoded, targetSize, circularFlag, roundSpec);
                        if (!shaped.isNull()) {
                            AvatarImageProvider::insertMemCache(memKey, shaped);
                            const QDateTime now = QDateTime::currentDateTime();
                            if (QFileInfo(cachePath).lastModified().secsTo(now) > kTouchIntervalSecs) {
                                QFile touched(cachePath);
                                if (touched.open(QIODevice::ReadWrite)) {
                                    touched.setFileTime(now, QFileDevice::FileModificationTime);
                                }
                            }
                        }
                    }
                }
                if (!shaped.isNull()) {
                    deliverState(s, shaped);
                    return;
                }
                if (decodeErr == QLatin1String("image too large")) {
                    ImageFailures::markTooLarge(urlStr);
                    failState(s, decodeErr);
                    return;
                }
            }
            QMutexLocker locker(&s->mutex);
            if (s->cancelled || !s->response) return;
            QMetaObject::invokeMethod(s->response, [weak, url, cachePath]() {
                if (const auto locked = weak.lock()) startNetworkFetch(locked, url, cachePath);
            }, Qt::QueuedConnection);
        });
    }

    ~AvatarResponse() override {
        QMutexLocker locker(&m_state->mutex);
        m_state->cancelled = true;
        m_state->response = nullptr;
    }

    void cancel() override {
        std::shared_ptr<State> s = m_state;
        QMutexLocker locker(&s->mutex);
        s->cancelled = true;
        s->image = QImage();
    }

    static void startNetworkFetch(const std::shared_ptr<State>& s, const QUrl& url, const QString& cachePath) {
        if (!url.isValid() || !url.scheme().startsWith("http")) {
            failState(s, QStringLiteral("unsupported URL"));
            return;
        }

        QNetworkRequest req(url);
        if (AvatarImageProvider::isMapTile(url)) {
#ifdef ZALOS_APP_VERSION
            req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("Zalos/") + QLatin1String(ZALOS_APP_VERSION));
#else
            req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("Zalos/1.0"));
#endif
            req.setRawHeader("Accept", "image/png,image/*;q=0.8");
        } else {
            req.setHeader(QNetworkRequest::UserAgentHeader,
                          "Mozilla/5.0 (X11; Linux x86_64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/130.0.0.0 Safari/537.36");
            req.setRawHeader("Referer", "https://chat.zalo.me/");
            req.setRawHeader("Accept", "image/avif,image/webp,image/apng,image/*,*/*;q=0.8");
        }
        req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
        req.setAttribute(QNetworkRequest::Http2AllowedAttribute, false);

        const std::weak_ptr<State> weak = s;
        QObject* app = QCoreApplication::instance();
        if (!app) {
            failState(s, QStringLiteral("unsupported URL"));
            return;
        }
        QMetaObject::invokeMethod(app, [weak, req, cachePath]() {
            const auto locked = weak.lock();
            if (!locked) return;
            {
                QMutexLocker locker(&locked->mutex);
                if (locked->cancelled || !locked->response) return;
            }
            QNetworkAccessManager* nam = sharedNam();
            if (!nam) {
                failState(locked, QStringLiteral("not a decodable image"));
                return;
            }
            const QString key = req.url().toString();
            auto& waiters = inflight()[key];
            const bool running = !waiters.isEmpty();
            waiters.append(weak);
            if (running) return;
            if (s_mapMirrorFirst && fetchFromMirror(nam, req, key, cachePath)) return;
            fetch(nam, req, key, cachePath, true);
        }, Qt::QueuedConnection);
    }

    static QHash<QString, QList<std::weak_ptr<State>>>& inflight() {
        static QHash<QString, QList<std::weak_ptr<State>>> map;
        return map;
    }

    static bool fetchFromMirror(QNetworkAccessManager* nam, QNetworkRequest req, const QString& key, const QString& cachePath) {
        const QUrl mirror = AvatarImageProvider::mapTileMirror(req.url());
        if (mirror.isEmpty()) return false;
        req.setUrl(mirror);
        fetch(nam, req, key, cachePath, true);
        return true;
    }

    static void noteMapTileFailure(const QUrl& url, const QString& key, bool unreachable) {
        if (!AvatarImageProvider::isMapTile(QUrl(key))) return;
        s_mapMirrorFirst = unreachable && url.toString() == key;
    }

    static void fetch(QNetworkAccessManager* nam, QNetworkRequest req, const QString& key, const QString& cachePath, bool allowRetry) {
        QNetworkRequest manual(req);
        manual.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
        s_guardedGet(
            [nam, manual](const QUrl& target) {
                QNetworkRequest next(manual);
                next.setUrl(target);
                return nam->get(next);
            },
            req.url(), 0,
            [nam, req, key, cachePath, allowRetry](QNetworkReply* reply) { watchFetch(nam, req, reply, key, cachePath, allowRetry); },
            [nam, req, key, cachePath, allowRetry](const QString& error, QNetworkReply::NetworkError code) {
                const bool transient = isTransientFetchError(code, 0);
                noteMapTileFailure(req.url(), key, transient);
                if (fetchFromMirror(nam, req, key, cachePath)) return;
                if (transient && allowRetry) {
                    QTimer::singleShot(kRetryDelayMs, nam, [nam, req, key, cachePath]() { fetch(nam, req, key, cachePath, false); });
                    return;
                }
                ImageFailures::markTransient(key, transient);
                const auto waiters = inflight().take(key);
                for (const auto& w : waiters) {
                    if (const auto s = w.lock()) failState(s, error);
                }
            });
    }

    static void watchFetch(QNetworkAccessManager* nam, const QNetworkRequest& req, QNetworkReply* reply,
                           const QString& key, const QString& cachePath, bool allowRetry) {
        reply->setReadBufferSize(kMaxAvatarBytes + 1);
        auto tooLarge = std::make_shared<bool>(false);
        QObject::connect(reply, &QNetworkReply::downloadProgress, reply, [reply, tooLarge](qint64 got, qint64 total) {
            if (got > kMaxAvatarBytes || total > kMaxAvatarBytes) {
                *tooLarge = true;
                reply->abort();
            }
        });
        QObject::connect(reply, &QNetworkReply::readyRead, reply, [reply, tooLarge]() {
            if (reply->bytesAvailable() > kMaxAvatarBytes) {
                *tooLarge = true;
                reply->abort();
            }
        });
        QObject::connect(reply, &QNetworkReply::finished, reply, [nam, req, reply, key, cachePath, allowRetry, tooLarge]() {
            reply->deleteLater();
            const QNetworkReply::NetworkError error = reply->error();
            const int httpStatus = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            const bool transient = !*tooLarge && isTransientFetchError(error, httpStatus);
            const bool retryable = transient
                                   && (error == QNetworkReply::RemoteHostClosedError
                                       || error == QNetworkReply::TemporaryNetworkFailureError
                                       || error == QNetworkReply::TimeoutError
                                       || httpStatus == 429 || httpStatus >= 500);
            if (error != QNetworkReply::NoError) {
                noteMapTileFailure(req.url(), key, transient && httpStatus == 0);
                if (fetchFromMirror(nam, req, key, cachePath)) return;
            }
            if (retryable && allowRetry) {
                QTimer::singleShot(kRetryDelayMs, nam, [nam, req, key, cachePath]() { fetch(nam, req, key, cachePath, false); });
                return;
            }
            const auto waiters = inflight().take(key);
            if (*tooLarge) {
                ImageFailures::markTooLarge(key);
                for (const auto& w : waiters) {
                    if (const auto s = w.lock()) failState(s, QStringLiteral("image too large"));
                }
                return;
            }
            ImageFailures::markTransient(key, transient);
            if (reply->error() != QNetworkReply::NoError || !reply->isOpen()) {
                const int status = httpStatus;
                const QString reason = reply->error() == QNetworkReply::NoError ? QStringLiteral("not a decodable image")
                                       : status > 0 ? QStringLiteral("HTTP %1").arg(status) : reply->errorString();
                for (const auto& w : waiters) {
                    if (const auto s = w.lock()) failState(s, reason);
                }
                return;
            }
            QVector<Spec> specs;
            for (const auto& w : waiters) {
                const auto s = w.lock();
                if (!s) continue;
                QMutexLocker locker(&s->mutex);
                if (!s->cancelled && s->response) {
                    specs.append(Spec{w, s->targetSize, s->circular, s->round, s->memKey});
                }
            }
            if (specs.isEmpty()) return;
            const QByteArray bytes = reply->readAll();
            if (bytes.size() > kMaxAvatarBytes) {
                ImageFailures::markTooLarge(key);
                for (const auto& spec : std::as_const(specs)) {
                    if (const auto s = spec.state.lock()) failState(s, QStringLiteral("image too large"));
                }
                return;
            }
            startDecode([bytes, cachePath, specs, key]() {
                const bool decodable = Media::MediaUtils::isAllowedImageBytes(bytes);
                if (decodable) {
                    QSaveFile out(cachePath);
                    if (out.open(QIODevice::WriteOnly)) {
                        if (out.write(bytes) == bytes.size()) out.commit();
                    }
                }
                QVector<QImage> images(specs.size());
                QVector<QString> errors(specs.size());
                if (decodable) {
                    QHash<QString, QImage> decodedBySpec;
                    for (int i = 0; i < specs.size(); ++i) {
                        auto it = decodedBySpec.constFind(specs[i].memKey);
                        if (it != decodedBySpec.constEnd()) {
                            images[i] = *it;
                            continue;
                        }
                        QBuffer buf;
                        buf.setData(bytes);
                        buf.open(QIODevice::ReadOnly);
                        QString decodeErr;
                        const QImage decoded = decodeMediaScaled(&buf, specs[i].targetSize, specs[i].circular, specs[i].round, &decodeErr);
                        images[i] = shape(decoded, specs[i].targetSize, specs[i].circular, specs[i].round);
                        if (!images[i].isNull()) {
                            AvatarImageProvider::insertMemCache(specs[i].memKey, images[i]);
                            decodedBySpec.insert(specs[i].memKey, images[i]);
                        } else {
                            errors[i] = decodeErr;
                        }
                    }
                }
                for (int i = 0; i < specs.size(); ++i) {
                    const auto s = specs[i].state.lock();
                    if (!s) continue;
                    if (!decodable) failState(s, QStringLiteral("not a decodable image"));
                    else if (images[i].isNull()) {
                        if (errors[i] == QLatin1String("image too large")) ImageFailures::markTooLarge(key);
                        failState(s, errors[i].isEmpty() ? QStringLiteral("decode failed") : errors[i]);
                    }
                    else deliverState(s, images[i]);
                }
            });
        });
    }

    struct Spec {
        std::weak_ptr<State> state;
        QSize targetSize;
        bool circular;
        RoundSpec round;
        QString memKey;
    };

    static QThreadPool& decodePool() {
        static QThreadPool pool;
        static const bool configured = [] {
            pool.setMaxThreadCount(2);
            pool.setExpiryTimeout(30000);
            return true;
        }();
        Q_UNUSED(configured);
        return pool;
    }

    static void startDecode(std::function<void()> task) {
        static std::atomic<int> pending{0};
        pending.fetch_add(1, std::memory_order_relaxed);
        decodePool().start([task = std::move(task)]() {
            task();
            if (pending.fetch_sub(1, std::memory_order_acq_rel) - 1 < decodePool().maxThreadCount()) {
                releaseThreadHeap();
            }
        });
    }

    static QImage shape(const QImage& source, const QSize& targetSize, bool circular, const RoundSpec& round) {
        if (source.isNull()) return QImage();
        if (circular) return AvatarImageProvider::makeCircular(source, targetSize.width());
        if (round.radius > 0) {
            return AvatarImageProvider::makeRounded(source, targetSize, round.radius, round.topOnly, round.crop, round.boxSize,
                                                    round.blur, round.tint, round.tintContrast);
        }
        const int maxW = targetSize.width() > 0 ? targetSize.width() : 2048;
        const int maxH = targetSize.height() > 0 ? targetSize.height() : qMax(maxW * 4, 2048);
        const bool oversized = source.width() > maxW || source.height() > maxH;
        const QImage fitted = oversized ? source.scaled(maxW, maxH, Qt::KeepAspectRatio, Qt::SmoothTransformation) : source;
        const bool uploadsAsIs = fitted.format() == QImage::Format_RGB32 || fitted.format() == QImage::Format_ARGB32_Premultiplied;
        return uploadsAsIs || fitted.depth() < kMinConvertedDepth ? fitted : fitted.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    }

    QQuickTextureFactory* textureFactory() const override {
        QMutexLocker locker(&m_state->mutex);
        return QQuickTextureFactory::textureFactoryForImage(m_state->image);
    }

    QString errorString() const override {
        QMutexLocker locker(&m_state->mutex);
        return m_state->image.isNull()
            ? (m_state->error.isEmpty() ? QStringLiteral("image unavailable") : m_state->error)
            : QString();
    }

private:
    static void failState(const std::shared_ptr<State>& s, const QString& reason) {
        QMutexLocker locker(&s->mutex);
        if (s->cancelled || !s->response) return;
        s->error = reason;
        s->image = QImage();
        QMetaObject::invokeMethod(s->response, &QQuickImageResponse::finished, Qt::QueuedConnection);
    }

    static void deliverState(const std::shared_ptr<State>& s, const QImage& shaped) {
        QMutexLocker locker(&s->mutex);
        if (s->cancelled || !s->response) return;
        s->image = shaped;
        QMetaObject::invokeMethod(s->response, &QQuickImageResponse::finished, Qt::QueuedConnection);
    }

    bool m_circular;
    int m_diameter;
    QSize m_targetSize;
    RoundSpec m_round;
    QString m_memKey;
    std::shared_ptr<State> m_state;
};

}

AvatarImageProvider::AvatarImageProvider(bool circular)
    : m_circular(circular) {
}

AvatarImageProvider::~AvatarImageProvider() = default;

QQuickImageResponse* AvatarImageProvider::requestImageResponse(const QString& id, const QSize& requestedSize) {
    return new AvatarResponse(id, requestedSize, m_circular);
}

QString AvatarImageProvider::cacheDirectory() {
    static const QString dir = [] {
        const QString path = QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + "/avatars";
        QDir().mkpath(path);
        return path;
    }();
    return dir;
}

QString AvatarImageProvider::cacheKey(const QUrl& url) {
    return QString::fromLatin1(QCryptographicHash::hash(url.toEncoded(), QCryptographicHash::Md5).toHex());
}

bool AvatarImageProvider::lookupMemCache(const QString& key, QImage* out) {
    QMutexLocker locker(&s_memCacheMutex);
    auto& cache = key.contains(QLatin1Char('@')) ? s_avatarMemCache : s_mediaMemCache;
    QImage* img = cache.object(key);
    if (img && !img->isNull()) {
        if (out) *out = *img;
        return true;
    }
    return false;
}

void AvatarImageProvider::insertMemCache(const QString& key, const QImage& image) {
    if (image.isNull()) return;
    const int costKiB = qMax<qsizetype>(1, image.sizeInBytes() / 1024);
    const bool isAvatar = key.contains(QLatin1Char('@'));
    if (!isAvatar && costKiB > kMaxCachedMediaImageKiB) return;
    QMutexLocker locker(&s_memCacheMutex);
    auto& cache = isAvatar ? s_avatarMemCache : s_mediaMemCache;
    cache.insert(key, new QImage(image), costKiB);
}

void AvatarImageProvider::releaseDecodedImages() {
    QMutexLocker locker(&s_memCacheMutex);
    s_avatarMemCache.clear();
    s_mediaMemCache.clear();
}

int AvatarImageProvider::decodedImageKiB() {
    QMutexLocker locker(&s_memCacheMutex);
    return int(s_avatarMemCache.totalCost() + s_mediaMemCache.totalCost());
}

void AvatarImageProvider::clearMemCache() {
    releaseDecodedImages();
    ImageFailures::clear();
}

QImage AvatarImageProvider::decodeScaled(QIODevice* device, const QSize& targetSize, bool circular, QString* errorOut) {
    return AvatarImageOps::decodeScaled(device, targetSize, circular, errorOut);
}

QImage AvatarImageProvider::makeCircular(const QImage& source, int diameter) {
    return AvatarImageOps::makeCircular(source, diameter);
}

qreal AvatarImageProvider::readableTintAlpha(const QImage& source, QRgb tint, qreal contrast) {
    return AvatarImageOps::readableTintAlpha(source, tint, contrast);
}

void AvatarImageProvider::boxBlur(QImage& image, int radius) {
    AvatarImageOps::boxBlur(image, radius);
}

QImage AvatarImageProvider::makeRounded(const QImage& source, const QSize& targetSize, int radius, bool topOnly,
                                        bool crop, const QSize& boxSize, int blur, QRgb tint, int tintContrast) {
    return AvatarImageOps::makeRounded(source, targetSize, radius, topOnly, crop, boxSize, blur, tint, tintContrast);
}

bool AvatarImageProvider::isMapTile(const QUrl& url) {
    return url.toString().startsWith(kMapTileBase);
}

QUrl AvatarImageProvider::mapTileMirror(const QUrl& url) {
    const QString text = url.toString();
    return text.startsWith(kMapTileBase) ? QUrl(kMapTileMirrorBase + text.mid(kMapTileBase.size())) : QUrl();
}

void AvatarImageProvider::setGuardedGetForTesting(GuardedGet get) {
    s_guardedGet = get ? std::move(get) : GuardedGet(&Zalos::Core::Network::startGuardedGet);
    s_mapMirrorFirst = false;
}

void AvatarImageProvider::setLocalMediaResolver(std::function<QString(const QString&)> resolver) {
    QMutexLocker locker(&s_localMediaMutex);
    s_localMediaResolver = std::move(resolver);
}

QString AvatarImageProvider::resolveLocalMedia(const QString& url) {
    std::function<QString(const QString&)> fn;
    {
        QMutexLocker locker(&s_localMediaMutex);
        fn = s_localMediaResolver;
    }
    return fn ? fn(url) : QString();
}

}

#include "network/timeouts.h"
#include "avatar_image_provider.h"
#include "../media/media_utils.h"
#include "../network/guarded_network_access_manager.h"
#include "memory_tuning.h"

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
#include <QPainter>
#include <QPainterPath>
#include <QPointer>
#include <QSaveFile>
#include <QStandardPaths>
#include <QThread>
#include <QCoreApplication>
#include <QThreadPool>
#include <QTimer>
#include <QUrl>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <functional>
#include <memory>
#include <vector>

namespace Zalos::Core::Platform {

namespace {

constexpr int kDefaultDiameter = 96;
constexpr int kDefaultCoverWidth = 0;
constexpr int kMaxAvatarCacheKiB = 8 * 1024;
constexpr int kMaxMediaCacheKiB = 4 * 1024;
constexpr int kMaxCachedMediaImageKiB = 4 * 1024;
constexpr int kRetryDelayMs = 750;
constexpr qint64 kTouchIntervalSecs = 24 * 3600;
constexpr qint64 kMaxAvatarBytes = 32LL * 1024 * 1024;

QMutex s_memCacheMutex;
QCache<QString, QImage> s_avatarMemCache(kMaxAvatarCacheKiB);
QCache<QString, QImage> s_mediaMemCache(kMaxMediaCacheKiB);
QMutex s_tooLargeMutex;
QSet<QString> s_tooLargeUrls;
QMutex s_transientMutex;
QSet<QString> s_transientUrls;

bool isTransientFetchError(QNetworkReply::NetworkError error, int httpStatus) {
    if (httpStatus > 0) return httpStatus == 408 || httpStatus == 429 || httpStatus >= 500;
    const int code = static_cast<int>(error);
    return (code >= 1 && code < 200) || (code >= 400 && code < 500);
}
QMutex s_localMediaMutex;
std::function<QString(const QString&)> s_localMediaResolver;

QNetworkAccessManager* sharedNam() {
    static QPointer<QNetworkAccessManager> s_nam;
    if (!s_nam) {
        s_nam = new Network::SafeNetworkAccessManager(QCoreApplication::instance());
        s_nam->setTransferTimeout(Zalos::Core::Network::Timeouts::kAvatarTransferMs);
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
                            if (decodeErr == QLatin1String("image too large")) AvatarImageProvider::markTooLarge(urlStr);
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
                    AvatarImageProvider::markTooLarge(urlStr);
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
        if (url.host().endsWith(QLatin1String("openstreetmap.org"), Qt::CaseInsensitive)) {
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
            if (!running) fetch(nam, req, cachePath, true);
        }, Qt::QueuedConnection);
    }

    static QHash<QString, QList<std::weak_ptr<State>>>& inflight() {
        static QHash<QString, QList<std::weak_ptr<State>>> map;
        return map;
    }

    static void fetch(QNetworkAccessManager* nam, QNetworkRequest req, const QString& cachePath, bool allowRetry) {
        QNetworkRequest manual(req);
        manual.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
        const QString key = req.url().toString();
        Zalos::Core::Network::startGuardedGet(
            [nam, manual](const QUrl& target) {
                QNetworkRequest next(manual);
                next.setUrl(target);
                return nam->get(next);
            },
            req.url(), 0,
            [nam, req, cachePath, allowRetry](QNetworkReply* reply) { watchFetch(nam, req, reply, cachePath, allowRetry); },
            [nam, req, key, cachePath, allowRetry](const QString& error, QNetworkReply::NetworkError code) {
                const bool transient = isTransientFetchError(code, 0);
                if (transient && allowRetry) {
                    QTimer::singleShot(kRetryDelayMs, nam, [nam, req, cachePath]() { fetch(nam, req, cachePath, false); });
                    return;
                }
                AvatarImageProvider::markTransientFailure(key, transient);
                const auto waiters = inflight().take(key);
                for (const auto& w : waiters) {
                    if (const auto s = w.lock()) failState(s, error);
                }
            });
    }

    static void watchFetch(QNetworkAccessManager* nam, const QNetworkRequest& req, QNetworkReply* reply,
                           const QString& cachePath, bool allowRetry) {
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
        QObject::connect(reply, &QNetworkReply::finished, reply, [nam, req, reply, cachePath, allowRetry, tooLarge]() {
            reply->deleteLater();
            const QString key = req.url().toString();
            const QNetworkReply::NetworkError error = reply->error();
            const int httpStatus = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            const bool transient = !*tooLarge && isTransientFetchError(error, httpStatus);
            const bool retryable = transient
                                   && (error == QNetworkReply::RemoteHostClosedError
                                       || error == QNetworkReply::TemporaryNetworkFailureError
                                       || error == QNetworkReply::TimeoutError
                                       || httpStatus == 429 || httpStatus >= 500);
            if (retryable && allowRetry) {
                QTimer::singleShot(kRetryDelayMs, nam, [nam, req, cachePath]() { fetch(nam, req, cachePath, false); });
                return;
            }
            const auto waiters = inflight().take(key);
            if (*tooLarge) {
                AvatarImageProvider::markTooLarge(key);
                for (const auto& w : waiters) {
                    if (const auto s = w.lock()) failState(s, QStringLiteral("image too large"));
                }
                return;
            }
            AvatarImageProvider::markTransientFailure(key, transient);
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
                AvatarImageProvider::markTooLarge(key);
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
                        if (errors[i] == QLatin1String("image too large")) AvatarImageProvider::markTooLarge(key);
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
        if (source.width() > maxW || source.height() > maxH) {
            return source.scaled(maxW, maxH, Qt::KeepAspectRatio, Qt::SmoothTransformation);
        }
        return source;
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

void AvatarImageProvider::clearMemCache() {
    releaseDecodedImages();
    trimTransientCaches();
}

void AvatarImageProvider::trimTransientCaches() {
    {
        QMutexLocker tl(&s_tooLargeMutex);
        s_tooLargeUrls.clear();
    }
    QMutexLocker trl(&s_transientMutex);
    s_transientUrls.clear();
}

void AvatarImageProvider::markTransientFailure(const QString& url, bool transient) {
    if (url.isEmpty()) return;
    const QString key = QUrl(url).toString();
    QMutexLocker locker(&s_transientMutex);
    if (!transient) {
        s_transientUrls.remove(key);
        return;
    }
    if (s_transientUrls.size() >= 512) s_transientUrls.clear();
    s_transientUrls.insert(key);
}

bool AvatarImageProvider::isTransientFailure(const QString& url) {
    if (url.isEmpty()) return false;
    const QString key = QUrl(url).toString();
    QMutexLocker locker(&s_transientMutex);
    return s_transientUrls.contains(key);
}

void AvatarImageProvider::markTooLarge(const QString& url) {
    if (url.isEmpty()) return;
    QMutexLocker locker(&s_tooLargeMutex);
    if (s_tooLargeUrls.size() >= 256) s_tooLargeUrls.clear();
    s_tooLargeUrls.insert(url);
}

bool AvatarImageProvider::isTooLarge(const QString& url) {
    if (url.isEmpty()) return false;
    QMutexLocker locker(&s_tooLargeMutex);
    return s_tooLargeUrls.contains(url);
}

QImage AvatarImageProvider::decodeScaled(QIODevice* device, const QSize& targetSize, bool circular, QString* errorOut) {
    if (errorOut) errorOut->clear();
    if (!device) return {};
    QImageReader reader(device);
    reader.setAutoTransform(true);
    if (!reader.canRead() || !Media::MediaUtils::isAllowedImageFormat(reader.format())) {
        if (errorOut) *errorOut = QStringLiteral("not a decodable image");
        return {};
    }
    const QSize orig = reader.size();
    if (orig.isValid() && (orig.width() <= 0 || orig.height() <= 0)) {
        if (errorOut) *errorOut = QStringLiteral("not a decodable image");
        return {};
    }
    if (orig.isValid() && (orig.width() > 16384 || orig.height() > 16384
                           || qint64(orig.width()) * qint64(orig.height()) > 64LL * 1024 * 1024)) {
        if (errorOut) *errorOut = QStringLiteral("image too large");
        return {};
    }
    if (orig.isValid() && orig.width() > 0 && orig.height() > 0) {
        if (circular) {
            const int d = qMax(8, targetSize.width());
            const int minSide = qMin(orig.width(), orig.height());
            if (minSide > d) {
                reader.setScaledSize(orig.scaled(d, d, Qt::KeepAspectRatioByExpanding));
            }
        } else {
            const int maxW = qMin(targetSize.width() > 0 ? targetSize.width() : 2048, 4096);
            const int maxH = qMin(targetSize.height() > 0 ? targetSize.height() : qMax(maxW * 4, 2048), 4096);
            if (orig.width() > maxW || orig.height() > maxH) {
                QSize scaled = orig.scaled(maxW, maxH, Qt::KeepAspectRatio);
                scaled.setWidth(qMax(1, scaled.width()));
                scaled.setHeight(qMax(1, scaled.height()));
                reader.setScaledSize(scaled);
            }
        }
    }
    const QByteArray format = reader.format().toLower();
    const bool fullDecode = orig.isValid() && qint64(orig.width()) * qint64(orig.height()) > 16LL * 1024 * 1024
        && format != "jpeg" && format != "jpg";
    static QMutex bigDecodeMutex;
    std::unique_ptr<QMutexLocker<QMutex>> bigDecode;
    if (fullDecode) bigDecode = std::make_unique<QMutexLocker<QMutex>>(&bigDecodeMutex);
    const QImage img = reader.read();
    bigDecode.reset();
    if (img.isNull() && errorOut && errorOut->isEmpty()) {
        *errorOut = reader.error() == QImageReader::InvalidDataError ? QStringLiteral("not a decodable image")
                                                                    : reader.errorString();
    }
    return img;
}

QImage AvatarImageProvider::makeCircular(const QImage& source, int diameter) {
    const int d = qMax(8, diameter);
    const int side = qMin(source.width(), source.height());
    const QRectF srcRect((source.width() - side) / 2.0, (source.height() - side) / 2.0, side, side);

    QImage out(d, d, QImage::Format_ARGB32_Premultiplied);
    out.fill(Qt::transparent);
    QPainter painter(&out);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setRenderHint(QPainter::SmoothPixmapTransform, true);
    QPainterPath clip;
    clip.addEllipse(QRectF(0, 0, d, d));
    painter.setClipPath(clip);
    painter.drawImage(QRectF(0, 0, d, d), source, srcRect);
    painter.end();
    return out.copy();
}

qreal AvatarImageProvider::readableTintAlpha(const QImage& source, QRgb tint, qreal contrast) {
    const QImage image = source.format() == QImage::Format_ARGB32_Premultiplied
                             ? source
                             : source.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    const auto grayOf = [](double luminance) {
        const double c = qBound(0.0, luminance, 1.0);
        return 255.0 * (c <= 0.0031308 ? 12.92 * c : 1.055 * std::pow(c, 1.0 / 2.4) - 0.055);
    };
    const qreal ratio = qMax<qreal>(1.0, contrast);
    const double lightTextMaxGray = grayOf(1.05 / ratio - 0.05);
    const double darkTextMinGray = grayOf(ratio * 0.06 - 0.05);
    const auto gray = [](QRgb px) { return 0.2126 * qRed(px) + 0.7152 * qGreen(px) + 0.0722 * qBlue(px); };
    std::vector<double> levels;
    levels.reserve(size_t(image.width() / 2 + 1) * size_t(image.height() / 2 + 1));
    for (int y = 0; y < image.height(); y += 2) {
        const auto* row = reinterpret_cast<const QRgb*>(image.constScanLine(y));
        for (int x = 0; x < image.width(); x += 2) {
            const QRgb px = row[x];
            if (qAlpha(px) == 0) continue;
            levels.push_back(gray(qUnpremultiply(px)));
        }
    }
    if (levels.empty()) return 0.0;
    std::sort(levels.begin(), levels.end());
    const auto quantile = [&levels](double q) { return levels[size_t(q * double(levels.size() - 1))]; };
    const double surface = gray(tint);
    if (surface < 128.0) {
        const double bright = quantile(0.9);
        if (bright <= lightTextMaxGray) return 0.0;
        return qBound(0.0, (bright - lightTextMaxGray) / qMax(1.0, bright - surface), 1.0);
    }
    const double dark = quantile(0.1);
    if (dark >= darkTextMinGray) return 0.0;
    return qBound(0.0, (darkTextMinGray - dark) / qMax(1.0, surface - dark), 1.0);
}

void AvatarImageProvider::boxBlur(QImage& image, int radius) {
    if (image.isNull() || radius <= 0) return;
    if (image.format() != QImage::Format_ARGB32_Premultiplied) image = image.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    const int w = image.width();
    const int h = image.height();
    const int r = qMin(radius, qMax(w, h));
    const int span = 2 * r + 1;
    std::vector<QRgb> line(size_t(qMax(w, h)));
    const auto pass = [&](QRgb* base, int count, int stride) {
        for (int i = 0; i < count; ++i) line[size_t(i)] = base[qsizetype(i) * stride];
        quint32 sum[4] = {0, 0, 0, 0};
        const auto add = [&](QRgb px, int sign) {
            sum[0] += quint32(sign * qAlpha(px));
            sum[1] += quint32(sign * qRed(px));
            sum[2] += quint32(sign * qGreen(px));
            sum[3] += quint32(sign * qBlue(px));
        };
        const auto at = [&](int i) { return line[size_t(qBound(0, i, count - 1))]; };
        for (int i = -r; i <= r; ++i) add(at(i), 1);
        for (int i = 0; i < count; ++i) {
            base[qsizetype(i) * stride] = qRgba(int(sum[1] / quint32(span)), int(sum[2] / quint32(span)),
                                               int(sum[3] / quint32(span)), int(sum[0] / quint32(span)));
            add(at(i + r + 1), 1);
            add(at(i - r), -1);
        }
    };
    auto* bits = reinterpret_cast<QRgb*>(image.bits());
    const int stride = int(image.bytesPerLine() / sizeof(QRgb));
    for (int iter = 0; iter < 3; ++iter) {
        for (int y = 0; y < h; ++y) pass(bits + qsizetype(y) * stride, w, 1);
        for (int x = 0; x < w; ++x) pass(bits + x, h, stride);
    }
}

QImage AvatarImageProvider::makeRounded(const QImage& source, const QSize& targetSize, int radius, bool topOnly,
                                        bool crop, const QSize& boxSize, int blur, QRgb tint, int tintContrast) {
    if (source.isNull()) return {};
    const int maxW = qMin(targetSize.width() > 0 ? targetSize.width() : 2048, 2048);
    const int maxH = qMin(targetSize.height() > 0 ? targetSize.height()
                                                  : (targetSize.width() > 0 ? qMax(targetSize.width() * 4, 2048) : 2048),
                          2048);

    QImage drawSource = source;
    QRectF srcRect(0, 0, source.width(), source.height());
    int outW = source.width();
    int outH = source.height();
    qreal rPx = qreal(radius);

    if (crop) {
        const QSize base = (boxSize.width() > 0 && boxSize.height() > 0) ? boxSize : source.size();
        const QSize fitted = (targetSize.width() > 0 || targetSize.height() > 0)
            ? base.scaled(maxW, maxH, Qt::KeepAspectRatio)
            : base;
        outW = qBound(8, fitted.width(), 2048);
        outH = qBound(8, fitted.height(), 2048);
        const qreal dstAspect = qreal(outW) / qreal(outH);
        const qreal srcAspect = qreal(source.width()) / qreal(qMax(1, source.height()));
        if (srcAspect > dstAspect) {
            const qreal cropW = source.height() * dstAspect;
            srcRect = QRectF((source.width() - cropW) / 2.0, 0.0, cropW, source.height());
        } else if (srcAspect < dstAspect) {
            const qreal cropH = source.width() / dstAspect;
            srcRect = QRectF(0.0, (source.height() - cropH) / 2.0, source.width(), cropH);
        }
        if (boxSize.width() > 0) {
            rPx = qreal(radius) * (qreal(outW) / qreal(boxSize.width()));
        }
    } else {
        if (drawSource.width() > maxW || drawSource.height() > maxH) {
            drawSource = drawSource.scaled(maxW, maxH, Qt::KeepAspectRatio, Qt::SmoothTransformation);
        }
        outW = qMax(1, drawSource.width());
        outH = qMax(1, drawSource.height());
        srcRect = QRectF(0, 0, outW, outH);
        if (boxSize.width() > 0 && boxSize.height() > 0) {
            rPx = qreal(radius) * qMax(qreal(outW) / qreal(boxSize.width()), qreal(outH) / qreal(boxSize.height()));
        }
    }

    rPx = qBound<qreal>(0.0, rPx, qMin(outW, outH) / 2.0);
    if (blur > 0 || qAlpha(tint) > 0) {
        QImage flat(outW, outH, QImage::Format_ARGB32_Premultiplied);
        flat.fill(Qt::transparent);
        {
            QPainter flatPainter(&flat);
            flatPainter.setRenderHint(QPainter::SmoothPixmapTransform, true);
            flatPainter.drawImage(QRectF(0, 0, outW, outH), drawSource, srcRect);
        }
        if (blur > 0) {
            const qreal scale = boxSize.width() > 0 ? qreal(outW) / qreal(boxSize.width()) : 1.0;
            boxBlur(flat, qBound(1, int(std::lround(blur * scale)), 128));
        }
        if (qAlpha(tint) > 0) {
            const qreal maxAlpha = qAlpha(tint) / 255.0;
            const qreal alpha = tintContrast > 0 ? qMin(maxAlpha, readableTintAlpha(flat, tint, tintContrast / 10.0)) : maxAlpha;
            if (alpha > 0.0) {
                QPainter tintPainter(&flat);
                tintPainter.fillRect(QRectF(0, 0, outW, outH), QColor(qRed(tint), qGreen(tint), qBlue(tint), qRound(alpha * 255.0)));
            }
        }
        drawSource = flat;
        srcRect = QRectF(0, 0, outW, outH);
    }
    if (rPx <= 0.0) {
        if (crop && (srcRect.size() != QSizeF(drawSource.size()) || outW != drawSource.width() || outH != drawSource.height())) {
            QImage out(outW, outH, QImage::Format_ARGB32_Premultiplied);
            out.fill(Qt::transparent);
            QPainter painter(&out);
            painter.setRenderHint(QPainter::SmoothPixmapTransform, true);
            painter.drawImage(QRectF(0, 0, outW, outH), drawSource, srcRect);
            painter.end();
            return out.copy();
        }
        return drawSource;
    }

    QImage out(outW, outH, QImage::Format_ARGB32_Premultiplied);
    out.fill(Qt::transparent);
    QPainter painter(&out);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setRenderHint(QPainter::SmoothPixmapTransform, true);
    QPainterPath clip;
    if (topOnly) {
        const qreal d = rPx * 2.0;
        clip.moveTo(0.0, outH);
        clip.lineTo(0.0, rPx);
        clip.arcTo(QRectF(0.0, 0.0, d, d), 180.0, -90.0);
        clip.lineTo(outW - rPx, 0.0);
        clip.arcTo(QRectF(outW - d, 0.0, d, d), 90.0, -90.0);
        clip.lineTo(outW, outH);
        clip.closeSubpath();
    } else {
        clip.addRoundedRect(QRectF(0.0, 0.0, outW, outH), rPx, rPx);
    }
    painter.setClipPath(clip);
    painter.drawImage(QRectF(0.0, 0.0, outW, outH), drawSource, srcRect);
    painter.end();
    return out.copy();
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

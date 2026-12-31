#pragma once

#include <QNetworkReply>
#include <QQuickAsyncImageProvider>
#include <QSize>
#include <QString>
#include <functional>

class QNetworkAccessManager;
class QUrl;

namespace Zalos::Core::Platform {

class AvatarImageProvider : public QQuickAsyncImageProvider {
public:
    using GuardedGet = std::function<void(const std::function<QNetworkReply*(const QUrl&)>& fetch, const QUrl& url, int hop,
                                          std::function<void(QNetworkReply*)> onReply,
                                          std::function<void(const QString&, QNetworkReply::NetworkError)> onError)>;

    explicit AvatarImageProvider(bool circular = true);
    ~AvatarImageProvider() override;

    QQuickImageResponse* requestImageResponse(const QString& id, const QSize& requestedSize) override;

    static QImage decodeScaled(QIODevice* device, const QSize& targetSize, bool circular, QString* errorOut = nullptr);
    static QImage decodeScaled(QIODevice* device, int targetWidth, bool circular, QString* errorOut = nullptr) {
        return decodeScaled(device, QSize(targetWidth, 0), circular, errorOut);
    }
    static QImage makeCircular(const QImage& source, int diameter);
    static QImage makeRounded(const QImage& source, const QSize& targetSize, int radius, bool topOnly, bool crop, const QSize& boxSize,
                              int blur = 0, QRgb tint = 0, int tintContrast = 0);
    static void boxBlur(QImage& image, int radius);
    static qreal readableTintAlpha(const QImage& source, QRgb tint, qreal contrast);
    static QString cacheDirectory();
    static QString cacheKey(const QUrl& url);

    static bool lookupMemCache(const QString& key, QImage* out);
    static void insertMemCache(const QString& key, const QImage& image);
    static void clearMemCache();
    static void releaseDecodedImages();
    static int decodedImageKiB();
    static void setLocalMediaResolver(std::function<QString(const QString&)> resolver);
    static QString resolveLocalMedia(const QString& url);
    static bool isMapTile(const QUrl& url);
    static QUrl mapTileMirror(const QUrl& url);
    static void setGuardedGetForTesting(GuardedGet get);

private:
    bool m_circular{true};
};

}

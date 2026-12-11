#pragma once

#include <QString>
#include <QByteArray>

namespace Zalos::Core::Media {

class MediaUtils {
public:
    static bool generateThumbnailFs(const QString& inputPath, const QString& outputPath, int width, int height, int quality = 85);

    static QByteArray generateThumbnailBuffer(const QByteArray& inputBuffer, int width, int height, int quality = 85);

    static QString videoThumbCacheDir();
    static QString cachedVideoThumbPath(const QString& key);
    static QString saveVideoThumbCache(const QString& key, const QByteArray& pngBytes);
    static QString generateCachedThumbnailFs(const QString& inputPath, const QString& cacheKey, int width = 256, int height = 256);

    static bool isJxlSupported();
    static bool isAllowedImageFormat(const QByteArray& format);
    static bool isAllowedImageBytes(const QByteArray& bytes);

    static bool isIrCamera(const QString& deviceLabel);

};

}

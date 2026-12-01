#pragma once

#include <QString>
#include <QByteArray>

namespace Zalos::Core::Media {

class MediaUtils {
public:
    static bool generateThumbnailFs(const QString& inputPath, const QString& outputPath, int width, int height, int quality = 85);

    static QByteArray generateThumbnailBuffer(const QByteArray& inputBuffer, int width, int height, int quality = 85);

    static bool isJxlSupported();

    static bool isIrCamera(const QString& deviceLabel);

};

}

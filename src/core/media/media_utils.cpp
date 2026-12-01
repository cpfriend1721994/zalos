#include "media_utils.h"

#include <QImage>
#include <QImageReader>
#include <QImageWriter>
#include <QBuffer>
#include <QFileInfo>
#include <QDir>

namespace Zalos::Core::Media {

bool MediaUtils::generateThumbnailFs(const QString& inputPath, const QString& outputPath, int width, int height, int quality) {
    if (inputPath.isEmpty() || outputPath.isEmpty() || width <= 0 || height <= 0) {
        return false;
    }

    QImageReader reader(inputPath);
    reader.setAutoTransform(true);
    QImage image = reader.read();
    if (image.isNull()) {
        return false;
    }

    QImage scaled = image.scaled(width, height, Qt::KeepAspectRatio, Qt::SmoothTransformation);

    QFileInfo outInfo(outputPath);
    QDir().mkpath(outInfo.absolutePath());

    QString format = outInfo.suffix().toLower();
    if (format.isEmpty()) format = "jpg";

    QImageWriter writer(outputPath, format.toLatin1());
    writer.setQuality(quality);
    return writer.write(scaled);
}

QByteArray MediaUtils::generateThumbnailBuffer(const QByteArray& inputBuffer, int width, int height, int quality) {
    if (inputBuffer.isEmpty() || width <= 0 || height <= 0) {
        return QByteArray();
    }

    QImage image;
    if (!image.loadFromData(inputBuffer)) {
        return QByteArray();
    }

    QImage scaled = image.scaled(width, height, Qt::KeepAspectRatio, Qt::SmoothTransformation);

    QByteArray outBytes;
    QBuffer buffer(&outBytes);
    buffer.open(QIODevice::WriteOnly);

    QImageWriter writer(&buffer, "JPG");
    writer.setQuality(quality);
    if (!writer.write(scaled)) {
        return QByteArray();
    }
    return outBytes;
}

bool MediaUtils::isJxlSupported() {
    return QImageReader::supportedImageFormats().contains("jxl");
}

bool MediaUtils::isIrCamera(const QString& deviceLabel) {
    if (deviceLabel.isEmpty()) return false;
    const QString s = deviceLabel.toLower();
    return s.contains("ir ") || s.contains(" ir") || s.contains("infrared")
        || s.contains("windows hello") || s.contains("ir-camera") || s.contains("ir_camera");
}

}

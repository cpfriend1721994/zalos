#include "media_utils.h"

#include <QImage>
#include <QImageReader>
#include <QImageWriter>
#include <QBuffer>
#include <QCryptographicHash>
#include <QDir>
#include <QFileInfo>
#include <QSaveFile>
#include <QSet>
#include <QStandardPaths>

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

    QBuffer source;
    source.setData(inputBuffer);
    if (!source.open(QIODevice::ReadOnly)) {
        return QByteArray();
    }
    QImageReader reader(&source);
    reader.setAutoTransform(true);
    QImage image = reader.read();
    if (image.isNull()) {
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

QString MediaUtils::videoThumbCacheDir() {
    QString base = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
    if (base.isEmpty()) base = QDir::tempPath();
    return base + QStringLiteral("/video_thumbs");
}

static QString videoThumbFilePath(const QString& key) {
    if (key.isEmpty()) return {};
    const QByteArray hash = QCryptographicHash::hash(key.toUtf8(), QCryptographicHash::Sha256).toHex();
    return MediaUtils::videoThumbCacheDir() + QLatin1Char('/') + QString::fromLatin1(hash) + QStringLiteral(".png");
}

QString MediaUtils::cachedVideoThumbPath(const QString& key) {
    const QString path = videoThumbFilePath(key);
    if (path.isEmpty()) return {};
    const QFileInfo fi(path);
    return (fi.exists() && fi.isFile() && fi.size() > 0) ? path : QString();
}

QString MediaUtils::saveVideoThumbCache(const QString& key, const QByteArray& pngBytes) {
    constexpr qsizetype kMaxThumbBytes = 16 * 1024 * 1024;
    constexpr int kMaxCachedFiles = 200;
    if (key.isEmpty() || pngBytes.isEmpty() || pngBytes.size() > kMaxThumbBytes) return {};
    const QString dirPath = videoThumbCacheDir();
    QDir dir(dirPath);
    if (!dir.exists() && !dir.mkpath(QStringLiteral("."))) return {};
    const QString target = videoThumbFilePath(key);
    QSaveFile file(target);
    if (!file.open(QIODevice::WriteOnly) || file.write(pngBytes) != pngBytes.size() || !file.commit()) {
        return {};
    }
    QFileInfoList entries = dir.entryInfoList(QStringList{QStringLiteral("*.png")}, QDir::Files, QDir::Time);
    for (int i = kMaxCachedFiles; i < entries.size(); ++i) {
        QFile::remove(entries.at(i).absoluteFilePath());
    }
    return target;
}

bool MediaUtils::isJxlSupported() {
    return QImageReader::supportedImageFormats().contains("jxl");
}

bool MediaUtils::isAllowedImageFormat(const QByteArray& format) {
    static const QSet<QByteArray> allowed{"jpeg", "png", "gif", "webp", "jxl"};
    return allowed.contains(format.toLower());
}

bool MediaUtils::isAllowedImageBytes(const QByteArray& bytes) {
    QBuffer buffer;
    buffer.setData(bytes);
    if (!buffer.open(QIODevice::ReadOnly)) return false;
    QImageReader reader(&buffer);
    return reader.canRead() && isAllowedImageFormat(reader.format());
}

bool MediaUtils::isIrCamera(const QString& deviceLabel) {
    if (deviceLabel.isEmpty()) return false;
    const QString s = deviceLabel.toLower();
    return s.contains("ir ") || s.contains(" ir") || s.contains("infrared")
        || s.contains("windows hello") || s.contains("ir-camera") || s.contains("ir_camera");
}

QString MediaUtils::timestampedFileName(const QString& fileName, const QDateTime& when) {
    const QString name = fileName.trimmed().isEmpty() ? QStringLiteral("zalos") : fileName.trimmed();
    const QString suffix = QFileInfo(name).suffix();
    const QString base = suffix.isEmpty() ? name : name.left(name.size() - suffix.size() - 1);
    const QString stamped = base + QLatin1Char('_') + when.toString(QStringLiteral("yyyyMMdd_HHmmss"));
    return suffix.isEmpty() ? stamped : stamped + QLatin1Char('.') + suffix;
}

QString MediaUtils::availableTimestampedPath(const QString& dir, const QString& fileName, const QDateTime& when) {
    const QDir target(dir);
    const QString stamped = timestampedFileName(fileName, when);
    QString candidate = target.filePath(stamped);
    if (!QFileInfo::exists(candidate)) return candidate;
    const QString suffix = QFileInfo(stamped).suffix();
    const QString base = suffix.isEmpty() ? stamped : stamped.left(stamped.size() - suffix.size() - 1);
    for (int n = 2; n < 1000; ++n) {
        const QString name = base + QLatin1Char('-') + QString::number(n) + (suffix.isEmpty() ? QString() : QLatin1Char('.') + suffix);
        candidate = target.filePath(name);
        if (!QFileInfo::exists(candidate)) return candidate;
    }
    return candidate;
}

}

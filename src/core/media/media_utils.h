#pragma once

#include <QString>
#include <QByteArray>
#include <QDateTime>

namespace Zalos::Core::Media {

class MediaUtils {
public:
    static bool isJxlSupported();
    static bool isAllowedImageFormat(const QByteArray& format);
    static bool isAllowedImageBytes(const QByteArray& bytes);

    static QByteArray imageFormatOf(const QString& path);
    static bool transcodeImage(const QString& source, const QString& target);
    static QString matchPhotoToSuffix(const QString& path);

    static bool isIrCamera(const QString& deviceLabel);
    static QString timestampedFileName(const QString& fileName, const QDateTime& when);
    static QString availableTimestampedPath(const QString& dir, const QString& fileName, const QDateTime& when);

};

}

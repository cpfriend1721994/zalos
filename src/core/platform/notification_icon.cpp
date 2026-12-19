#include "notification_icon.h"

#include "avatar_image_provider.h"
#include "../media/media_utils.h"

#include <QBuffer>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QMetaObject>
#include <QSaveFile>
#include <QThreadPool>
#include <QUrl>

namespace Zalos::Core::Platform {

namespace {

constexpr int kIconSize = 96;
constexpr qint64 kMaxSourceBytes = 32LL * 1024 * 1024;

struct Paths {
    QString source;
    QString derived;
};

Paths pathsFor(const QString& avatarUrl, const QString& cacheDir) {
    const QString key = AvatarImageProvider::cacheKey(QUrl(avatarUrl));
    return {cacheDir + QLatin1Char('/') + key, cacheDir + QStringLiteral("/notify/") + key + QStringLiteral(".png")};
}

QString freshDerived(const Paths& paths) {
    const QFileInfo derived(paths.derived);
    if (!derived.exists() || derived.size() == 0) return {};
    if (derived.lastModified() < QFileInfo(paths.source).lastModified()) return {};
    return paths.derived;
}

QString renderDerived(const Paths& paths) {
    QFile file(paths.source);
    if (file.size() > kMaxSourceBytes || !file.open(QIODevice::ReadOnly)) return {};
    const QByteArray bytes = file.readAll();
    file.close();
    if (!Media::MediaUtils::isAllowedImageBytes(bytes)) return {};

    QBuffer buffer;
    buffer.setData(bytes);
    if (!buffer.open(QIODevice::ReadOnly)) return {};
    const QImage decoded = AvatarImageProvider::decodeScaled(&buffer, QSize(kIconSize, kIconSize), true);
    if (decoded.isNull()) return {};
    const QImage scaled = decoded.scaled(kIconSize, kIconSize, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
    const QImage square = scaled.copy((scaled.width() - kIconSize) / 2, (scaled.height() - kIconSize) / 2, kIconSize, kIconSize);

    QDir().mkpath(QFileInfo(paths.derived).absolutePath());
    QSaveFile out(paths.derived);
    if (!out.open(QIODevice::WriteOnly) || !square.save(&out, "PNG") || !out.commit()) return {};
    return paths.derived;
}

}

QString NotificationIcon::resolve(const QString& avatarUrl, const QString& cacheDir) {
    if (avatarUrl.isEmpty()) return {};
    const Paths paths = pathsFor(avatarUrl, cacheDir);
    if (!QFileInfo::exists(paths.source)) return {};
    const QString fresh = freshDerived(paths);
    if (!fresh.isEmpty()) return fresh;
    return renderDerived(paths);
}

void NotificationIcon::resolveAsync(const QString& avatarUrl, QObject* context, const std::function<void(const QString&)>& done) {
    if (avatarUrl.isEmpty()) {
        done(QString());
        return;
    }
    const QString cacheDir = AvatarImageProvider::cacheDirectory();
    const Paths paths = pathsFor(avatarUrl, cacheDir);
    if (!QFileInfo::exists(paths.source)) {
        done(QString());
        return;
    }
    const QString fresh = freshDerived(paths);
    if (!fresh.isEmpty()) {
        done(fresh);
        return;
    }
    QThreadPool::globalInstance()->start([avatarUrl, cacheDir, context, done]() {
        const QString path = resolve(avatarUrl, cacheDir);
        QMetaObject::invokeMethod(context, [done, path]() { done(path); });
    });
}

}

#include "icon_image_provider.h"
#include "base/image_paint.h"
#include "icon_paths.h"

#include <QColor>
#include <QCoreApplication>
#include <QGuiApplication>
#include <QLinearGradient>
#include <QCache>
#include <QDir>
#include <QMutex>
#include <QMutexLocker>
#include <QPainter>
#include <QSet>
#include <QSvgRenderer>
#include <QUrl>

#include <cmath>

namespace Zalos::Core::Platform {

namespace {

qreal activeDevicePixelRatio() {
    qreal dpr = qApp ? qApp->devicePixelRatio() : 1.0;
    if (dpr <= 1.0) {
        bool ok = false;
        const qreal scale = qEnvironmentVariable("QT_SCALE_FACTOR").toDouble(&ok);
        if (ok && scale > 0.25 && scale < 1.0) dpr = scale;
    }
    return dpr > 0.0 ? dpr : 1.0;
}

QMutex& cacheMutex() {
    static QMutex mutex;
    return mutex;
}

QCache<QString, QImage>& emoticonCache() {
    static QCache<QString, QImage> cache(1024);
    return cache;
}

const QSet<QString>& emoticonNames() {
    static const QSet<QString> names = [] {
        QSet<QString> found;
        const QStringList files = QDir(QStringLiteral(":/Zalos/assets/emoticons")).entryList({QStringLiteral("*.svg")}, QDir::Files);
        for (const QString& file : files) found.insert(file.chopped(4));
        return found;
    }();
    return names;
}

QCache<QString, QImage>& dotCache() {
    static QCache<QString, QImage> cache(64);
    return cache;
}

QCache<QString, QImage>& svgIconCache() {
    static QCache<QString, QImage> cache(1024);
    return cache;
}

}

IconImageProvider::IconImageProvider() : QQuickImageProvider(QQuickImageProvider::Image) {}

void IconImageProvider::clearCaches() {
    QMutexLocker lock(&cacheMutex());
    svgIconCache().clear();
    dotCache().clear();
    emoticonCache().clear();
}

int IconImageProvider::cachedKiB() {
    QMutexLocker lock(&cacheMutex());
    return int(svgIconCache().totalCost() + dotCache().totalCost() + emoticonCache().totalCost());
}

QByteArray IconImageProvider::svgFor(bool filled, const QColor& color, const QString& pathData) {
    const QString rgb = color.name(QColor::HexRgb);
    const QString alpha = QString::number(color.alphaF(), 'f', 3);
    const QString paint = filled
        ? QStringLiteral("fill=\"%1\" fill-opacity=\"%2\"").arg(rgb, alpha)
        : QStringLiteral("fill=\"none\" stroke=\"%1\" stroke-opacity=\"%2\" stroke-width=\"1.5\" "
                         "stroke-linejoin=\"round\" stroke-linecap=\"round\"").arg(rgb, alpha);
    QString escaped = pathData;
    escaped.replace('&', "&amp;").replace('<', "&lt;").replace('"', "&quot;");
    return QStringLiteral("<svg xmlns=\"http://www.w3.org/2000/svg\" viewBox=\"0 0 24 24\" width=\"24\" height=\"24\">"
                          "<path d=\"%1\" %2/></svg>").arg(escaped, paint).toUtf8();
}

QImage IconImageProvider::requestImage(const QString& id, QSize* size, const QSize& requestedSize) {
    const QImage image = render(id, requestedSize);
    if (size) *size = image.size();
    return image;
}

QImage IconImageProvider::render(const QString& id, const QSize& requestedSize) {
    const qsizetype nameEnd = id.indexOf(QLatin1Char('/'));
    if (nameEnd > 1 && emoticonNames().contains(id.left(nameEnd))) {
        const QString name = id.left(nameEnd);
        const int logicalPx = qBound(8, id.mid(nameEnd + 1).toInt(), 128);
        const int phys = qMax(8, int(std::lround(logicalPx * activeDevicePixelRatio())));
        const QSize target = requestedSize.isValid() && !requestedSize.isEmpty() ? requestedSize : QSize(phys, phys);
        const QString key = name + QLatin1Char('@') + QString::number(target.width()) + QLatin1Char('x')
                            + QString::number(target.height());
        {
            QMutexLocker lock(&cacheMutex());
            if (const QImage* cached = emoticonCache().object(key)) return *cached;
        }
        QImage image(target, QImage::Format_ARGB32_Premultiplied);
        image.fill(Qt::transparent);
        QSvgRenderer renderer(QStringLiteral(":/Zalos/assets/emoticons/%1.svg").arg(name));
        if (renderer.isValid()) {
            paintOnImage(image, [&](QPainter& painter) {
                painter.setRenderHint(QPainter::Antialiasing, true);
                painter.setRenderHint(QPainter::SmoothPixmapTransform, true);
                renderer.render(&painter, QRectF(QPointF(0, 0), QSizeF(target)));
            });
        }
        const int costKb = qMax(1, int((image.sizeInBytes() + 1023) / 1024));
        if (costKb <= 128) {
            QMutexLocker lock(&cacheMutex());
            emoticonCache().insert(key, new QImage(image), costKb);
        }
        return image;
    }

    if (id.startsWith(QLatin1String("dot/"))) {
        const QStringList parts = id.split(QLatin1Char('/'));
        const QColor ring = parts.size() > 1 ? QColor(QUrl::fromPercentEncoding(parts[1].toUtf8())) : QColor(Qt::transparent);
        const QColor fill = parts.size() > 2 ? QColor(QUrl::fromPercentEncoding(parts[2].toUtf8())) : QColor(Qt::green);
        const int ratioPermille = parts.size() > 3 ? qBound(300, parts[3].toInt(), 1000) : 1000;
        const qreal ratio = ratioPermille / 1000.0;
        const qreal dpr = activeDevicePixelRatio();
        const int defPx = qMax(6, int(std::lround(14 * dpr)));
        const QSize target = requestedSize.isValid() && !requestedSize.isEmpty() ? requestedSize : QSize(defPx, defPx);
        const QString cacheKey = id + QLatin1Char('@') + QString::number(target.width()) + QLatin1Char('x')
                                 + QString::number(target.height());
        {
            QMutexLocker lock(&cacheMutex());
            if (const QImage* cached = dotCache().object(cacheKey)) return *cached;
        }
        QImage image(target, QImage::Format_ARGB32_Premultiplied);
        image.fill(Qt::transparent);
        paintOnImage(image, [&](QPainter& painter) {
            painter.setRenderHint(QPainter::Antialiasing, true);
            painter.setPen(Qt::NoPen);
            const QPointF center(target.width() / 2.0, target.height() / 2.0);
            const qreal outerR = (qMin(target.width(), target.height()) - 1.0) / 2.0;
            if (ring.isValid() && ring.alpha() > 0 && ratio < 0.999) {
                painter.setBrush(ring);
                painter.drawEllipse(center, outerR, outerR);
            }
            painter.setBrush(fill.isValid() ? fill : QColor(Qt::green));
            const qreal innerR = outerR * ratio;
            painter.drawEllipse(center, innerR, innerR);
        });
        const int costKb = qMax(1, int((image.sizeInBytes() + 1023) / 1024));
        if (costKb <= 64) {
            QMutexLocker lock(&cacheMutex());
            dotCache().insert(cacheKey, new QImage(image), costKb);
        }
        return image;
    }

    if (id == QLatin1String("hue")) {
        const QSize target = requestedSize.isValid() && !requestedSize.isEmpty() ? requestedSize : QSize(24, 24);
        QImage image(target, QImage::Format_ARGB32_Premultiplied);
        image.fill(Qt::transparent);
        QLinearGradient gradient(0, 0, target.width(), 0);
        for (int stop = 0; stop <= 6; ++stop) gradient.setColorAt(stop / 6.0, QColor::fromHsv((stop * 60) % 360, 255, 255));
        paintOnImage(image, [&](QPainter& painter) {
            painter.setRenderHint(QPainter::Antialiasing, true);
            painter.setPen(Qt::NoPen);
            painter.setBrush(gradient);
            const qreal radius = qMin(target.width(), target.height()) / 2.0;
            painter.drawRoundedRect(QRectF(QPointF(0, 0), QSizeF(target)), radius, radius);
        });
        return image;
    }

    const int first = id.indexOf('/');
    const int second = first < 0 ? -1 : id.indexOf('/', first + 1);
    const QSize target = requestedSize.isValid() && !requestedSize.isEmpty() ? requestedSize : QSize(24, 24);
    if (first < 0 || second < 0) {
        QImage empty(target, QImage::Format_ARGB32_Premultiplied);
        empty.fill(Qt::transparent);
        return empty;
    }
    const QString cacheKey = id + QLatin1Char('@') + QString::number(target.width()) + QLatin1Char('x')
                             + QString::number(target.height());
    {
        QMutexLocker lock(&cacheMutex());
        if (const QImage* cached = svgIconCache().object(cacheKey)) return *cached;
    }
    QImage image(target, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    const bool filled = id.left(first) != QLatin1String("s");
    const QColor color(QUrl::fromPercentEncoding(id.mid(first + 1, second - first - 1).toUtf8()));
    const QString path = iconPath(QStringView(id).sliced(second + 1));
    if (path.isEmpty()) return image;
    QSvgRenderer renderer(svgFor(filled, color.isValid() ? color : QColor(Qt::black), path));
    paintOnImage(image, [&](QPainter& painter) {
        painter.setRenderHint(QPainter::Antialiasing, true);
        painter.setRenderHint(QPainter::SmoothPixmapTransform, true);
        renderer.render(&painter, QRectF(QPointF(0, 0), QSizeF(target)));
    });
    const int costKb = qMax(1, int((image.sizeInBytes() + 1023) / 1024));
    if (costKb <= 128) {
        QMutexLocker lock(&cacheMutex());
        svgIconCache().insert(cacheKey, new QImage(image), costKb);
    }
    return image;
}

}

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

struct GlyphKey {
    QString name;
    QRgb color{0};
    int width{0};
    int height{0};
    bool filled{true};

    bool operator==(const GlyphKey&) const = default;
};

size_t qHash(const GlyphKey& key, size_t seed = 0) {
    return qHashMulti(seed, key.name, key.color, key.width, key.height, key.filled);
}

struct DotKey {
    QRgb ring{0};
    QRgb fill{0};
    int permille{1000};
    int width{0};
    int height{0};

    bool operator==(const DotKey&) const = default;
};

size_t qHash(const DotKey& key, size_t seed = 0) {
    return qHashMulti(seed, key.ring, key.fill, key.permille, key.width, key.height);
}

QCache<GlyphKey, QImage>& emoticonCache() {
    static QCache<GlyphKey, QImage> cache(1024);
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

QCache<DotKey, QImage>& dotCache() {
    static QCache<DotKey, QImage> cache(64);
    return cache;
}

QCache<GlyphKey, QImage>& svgIconCache() {
    static QCache<GlyphKey, QImage> cache(1024);
    return cache;
}

QSize sizeOr(const QSize& requested, int fallback) {
    return requested.isValid() && !requested.isEmpty() ? requested : QSize(fallback, fallback);
}

QImage blankImage(const QSize& size) {
    QImage image(size, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    return image;
}

void paintSvg(QImage& image, QSvgRenderer& renderer) {
    paintOnImage(image, [&](QPainter& painter) {
        painter.setRenderHint(QPainter::Antialiasing, true);
        painter.setRenderHint(QPainter::SmoothPixmapTransform, true);
        renderer.render(&painter, QRectF(QPointF(0, 0), QSizeF(image.size())));
    });
}

template <typename Key, typename Draw>
QImage cachedRender(QCache<Key, QImage>& cache, const Key& key, int maxKiB, Draw&& draw) {
    {
        QMutexLocker lock(&cacheMutex());
        if (const QImage* cached = cache.object(key)) return *cached;
    }
    QImage image = blankImage(QSize(key.width, key.height));
    if (!draw(image)) return image;
    const int costKiB = qMax(1, int((image.sizeInBytes() + 1023) / 1024));
    if (costKiB <= maxKiB) {
        QMutexLocker lock(&cacheMutex());
        cache.insert(key, new QImage(image), costKiB);
    }
    return image;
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
        const QSize target = sizeOr(requestedSize, phys);
        return cachedRender(emoticonCache(), GlyphKey{.name = name, .width = target.width(), .height = target.height()}, 128, [&](QImage& image) {
            QSvgRenderer renderer(QStringLiteral(":/Zalos/assets/emoticons/%1.svg").arg(name));
            if (renderer.isValid()) paintSvg(image, renderer);
            return true;
        });
    }

    if (id.startsWith(QLatin1String("dot/"))) {
        const QStringList parts = id.split(QLatin1Char('/'));
        const QColor ring = parts.size() > 1 ? QColor(QUrl::fromPercentEncoding(parts[1].toUtf8())) : QColor(Qt::transparent);
        const QColor fill = parts.size() > 2 ? QColor(QUrl::fromPercentEncoding(parts[2].toUtf8())) : QColor(Qt::green);
        const int permille = parts.size() > 3 ? parts[3].toInt() : 1000;
        const int fallback = qMax(6, int(std::lround(14 * activeDevicePixelRatio())));
        return renderDot(ring.isValid() ? ring : QColor(Qt::transparent), fill.isValid() ? fill : QColor(Qt::green), permille,
                         sizeOr(requestedSize, fallback));
    }

    if (id == QLatin1String("hue")) {
        const QSize target = sizeOr(requestedSize, 24);
        QImage image = blankImage(target);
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
    const QSize target = sizeOr(requestedSize, 24);
    if (first < 0 || second < 0) return blankImage(target);
    const QColor color(QUrl::fromPercentEncoding(id.mid(first + 1, second - first - 1).toUtf8()));
    return renderIcon(id.sliced(second + 1), color, QStringView(id).left(first) != QLatin1String("s"), target);
}

QImage IconImageProvider::renderIcon(const QString& name, const QColor& color, bool filled, const QSize& size) {
    const GlyphKey key{.name = name, .color = color.rgba(), .width = size.width(), .height = size.height(), .filled = filled};
    return cachedRender(svgIconCache(), key, 128, [&](QImage& image) {
        const QString path = iconPath(name);
        if (path.isEmpty()) return false;
        QSvgRenderer renderer(svgFor(filled, QColor::fromRgba(key.color), path));
        paintSvg(image, renderer);
        return true;
    });
}

QImage IconImageProvider::renderDot(const QColor& ring, const QColor& fill, int innerPermille, const QSize& size) {
    const DotKey key{.ring = ring.rgba(), .fill = fill.rgba(), .permille = qBound(300, innerPermille, 1000),
                     .width = size.width(), .height = size.height()};
    return cachedRender(dotCache(), key, 64, [&key](QImage& image) {
        paintOnImage(image, [&](QPainter& painter) {
            painter.setRenderHint(QPainter::Antialiasing, true);
            painter.setPen(Qt::NoPen);
            const QPointF center(image.width() / 2.0, image.height() / 2.0);
            const qreal outer = (qMin(image.width(), image.height()) - 1.0) / 2.0;
            if (qAlpha(key.ring) > 0 && key.permille < 999) {
                painter.setBrush(QColor::fromRgba(key.ring));
                painter.drawEllipse(center, outer, outer);
            }
            painter.setBrush(QColor::fromRgba(key.fill));
            const qreal inner = outer * key.permille / 1000.0;
            painter.drawEllipse(center, inner, inner);
        });
        return true;
    });
}

}

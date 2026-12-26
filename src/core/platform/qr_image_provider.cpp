#include "qr_image_provider.h"

#include <QFont>
#include <QFontMetricsF>
#include <QHash>
#include <QMutex>
#include <QMutexLocker>
#include <QPainter>
#include <QPainterPath>
#include <QStringList>

namespace Zalos::Core::Platform {

namespace {

struct QrEntry {
    int dim{0};
    QList<bool> modules;
    QrImageProvider::Style style{QrImageProvider::Style::Plain};
    QImage raw;
};

constexpr int kMaxEntries = 64;
constexpr int kDefaultPixels = 512;

QMutex& registryMutex() {
    static QMutex mutex;
    return mutex;
}

QHash<QString, QrEntry>& registry() {
    static QHash<QString, QrEntry> entries;
    return entries;
}

QStringList& registryOrder() {
    static QStringList order;
    return order;
}

qint64& registryCounter() {
    static qint64 counter = 0;
    return counter;
}

void drawRounded(QPainter& p, const QRectF& rect, qreal radius, const QColor& color) {
    QPainterPath path;
    path.addRoundedRect(rect, radius, radius);
    p.fillPath(path, color);
}

void drawBrandFinder(QPainter& p, qreal cell, int quiet, int mx, int my) {
    const QPointF origin((mx + quiet) * cell, (my + quiet) * cell);
    p.setBrush(Qt::black);
    p.drawRoundedRect(QRectF(origin, QSizeF(7 * cell, 7 * cell)), 2.2 * cell, 2.2 * cell, Qt::AbsoluteSize);
    p.setBrush(Qt::white);
    p.drawRoundedRect(QRectF(origin + QPointF(cell, cell), QSizeF(5 * cell, 5 * cell)), 1.4 * cell, 1.4 * cell, Qt::AbsoluteSize);
    p.setBrush(Qt::black);
    p.drawRoundedRect(QRectF(origin + QPointF(2 * cell, 2 * cell), QSizeF(3 * cell, 3 * cell)), 0.9 * cell, 0.9 * cell, Qt::AbsoluteSize);
}

void drawBrandBadge(QPainter& p, qreal cell, int quiet, int dim) {
    const QPointF centre((quiet + dim / 2.0) * cell, (quiet + dim / 2.0) * cell);
    const qreal radius = dim * cell * 0.125;
    const QString text = QStringLiteral("Zalo");
    p.setPen(Qt::NoPen);
    p.setBrush(Qt::white);
    p.drawEllipse(centre, radius * 1.18, radius * 1.18);
    p.setBrush(Qt::black);
    p.drawEllipse(centre, radius, radius);
    QFont font;
    font.setBold(true);
    font.setPixelSize(qMax(1, qRound(radius * 0.8)));
    const qreal maxWidth = radius * 1.5;
    const qreal width = QFontMetricsF(font).horizontalAdvance(text);
    if (width > maxWidth) font.setPixelSize(qMax(1, qRound(font.pixelSize() * maxWidth / width)));
    p.setFont(font);
    p.setPen(Qt::white);
    p.drawText(QRectF(centre.x() - radius, centre.y() - radius, 2 * radius, 2 * radius), Qt::AlignCenter, text);
}

QImage renderBrand(const QrEntry& entry, int pixels) {
    constexpr int quiet = 4;
    const int total = entry.dim + 2 * quiet;
    const qreal cell = static_cast<qreal>(pixels) / total;
    QImage image(pixels, pixels, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::white);
    QPainter p(&image);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setPen(Qt::NoPen);
    p.setBrush(Qt::black);
    for (int y = 0; y < entry.dim; ++y) {
        for (int x = 0; x < entry.dim; ++x) {
            const bool finder = (x < 7 && y < 7) || (x >= entry.dim - 7 && y < 7) || (x < 7 && y >= entry.dim - 7);
            if (finder || !entry.modules.at(y * entry.dim + x)) continue;
            p.drawEllipse(QRectF((x + quiet) * cell, (y + quiet) * cell, cell, cell).adjusted(cell * 0.06, cell * 0.06, -cell * 0.06, -cell * 0.06));
        }
    }
    drawBrandFinder(p, cell, quiet, 0, 0);
    drawBrandFinder(p, cell, quiet, entry.dim - 7, 0);
    drawBrandFinder(p, cell, quiet, 0, entry.dim - 7);
    drawBrandBadge(p, cell, quiet, entry.dim);
    p.end();
    return image;
}

void drawZaloEye(QPainter& p, qreal cell, int quiet, int mx, int my) {
    const QPointF origin((mx + quiet) * cell, (my + quiet) * cell);
    const QColor blue(QStringLiteral("#0068FF"));
    const qreal radius = cell * 2.2;
    drawRounded(p, QRectF(origin, QSizeF(7 * cell, 7 * cell)), radius, blue);
    drawRounded(p, QRectF(origin + QPointF(cell, cell), QSizeF(5 * cell, 5 * cell)), radius * 0.7, Qt::white);
    drawRounded(p, QRectF(origin + QPointF(2 * cell, 2 * cell), QSizeF(3 * cell, 3 * cell)), radius * 0.45, blue);
}

}

QrImageProvider::QrImageProvider() : QQuickImageProvider(QQuickImageProvider::Image) {}

QString QrImageProvider::publish(int dim, const QList<bool>& modules, Style style) {
    if (dim <= 0 || modules.size() < qsizetype(dim) * dim) return {};
    QMutexLocker lock(&registryMutex());
    const QString key = QStringLiteral("qr%1").arg(++registryCounter());
    registry().insert(key, QrEntry{dim, modules, style});
    registryOrder().append(key);
    while (registryOrder().size() > kMaxEntries) registry().remove(registryOrder().takeFirst());
    return QStringLiteral("image://qr/%1").arg(key);
}

QString QrImageProvider::publishImage(const QImage& image) {
    if (image.isNull()) return {};
    QMutexLocker lock(&registryMutex());
    const QString key = QStringLiteral("qr%1").arg(++registryCounter());
    QrEntry entry;
    entry.raw = image;
    registry().insert(key, entry);
    registryOrder().append(key);
    while (registryOrder().size() > kMaxEntries) registry().remove(registryOrder().takeFirst());
    return QStringLiteral("image://qr/%1").arg(key);
}

void QrImageProvider::clearRegistry() {
    QMutexLocker lock(&registryMutex());
    registry().clear();
    registryOrder().clear();
}

QImage QrImageProvider::requestImage(const QString& id, QSize* size, const QSize& requestedSize) {
    QrEntry entry;
    {
        QMutexLocker lock(&registryMutex());
        entry = registry().value(id);
    }
    const int pixels = requestedSize.isValid() ? qMax(requestedSize.width(), requestedSize.height()) : kDefaultPixels;
    if (!entry.raw.isNull()) {
        QImage scaled = entry.raw.scaled(pixels, pixels, Qt::KeepAspectRatio, Qt::SmoothTransformation);
        if (size) *size = scaled.size();
        return scaled;
    }
    if (entry.dim > 0 && entry.style == Style::ZaloBrand) {
        QImage branded = renderBrand(entry, pixels);
        if (size) *size = branded.size();
        return branded;
    }
    if (entry.dim <= 0) {
        QImage blank(pixels, pixels, QImage::Format_ARGB32_Premultiplied);
        blank.fill(Qt::white);
        if (size) *size = blank.size();
        return blank;
    }
    const int quiet = entry.style == Style::ZaloEyes ? 4 : 2;
    const int total = entry.dim + 2 * quiet;
    const qreal cell = static_cast<qreal>(pixels) / total;
    QImage image(pixels, pixels, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::white);
    QPainter p(&image);
    p.setRenderHint(QPainter::Antialiasing, entry.style == Style::ZaloEyes);
    if (entry.style == Style::ZaloEyes) {
        for (int y = 0; y < entry.dim; ++y) {
            for (int x = 0; x < entry.dim; ++x) {
                const bool eye = (x < 7 && y < 7) || (x >= entry.dim - 7 && y < 7) || (x < 7 && y >= entry.dim - 7);
                if (eye || !entry.modules.at(y * entry.dim + x)) continue;
                p.fillRect(QRectF((x + quiet) * cell, (y + quiet) * cell, cell, cell), Qt::black);
            }
        }
        drawZaloEye(p, cell, quiet, 0, 0);
        drawZaloEye(p, cell, quiet, entry.dim - 7, 0);
        drawZaloEye(p, cell, quiet, 0, entry.dim - 7);
    } else {
        for (int y = 0; y < entry.dim; ++y) {
            for (int x = 0; x < entry.dim; ++x) {
                if (!entry.modules.at(y * entry.dim + x)) continue;
                p.fillRect(QRectF((x + quiet) * cell, (y + quiet) * cell, cell, cell), Qt::black);
            }
        }
    }
    p.end();
    if (size) *size = image.size();
    return image;
}

}

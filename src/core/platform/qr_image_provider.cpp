#include "qr_image_provider.h"

#include "base/text_fold.h"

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
    QImage badge;
    QrImageProvider::BadgeShape badgeShape{QrImageProvider::BadgeShape::Pill};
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

void drawCircularAvatarBadge(QPainter& p, const QImage& avatar, const QPointF& centre, qreal radius) {
    if (avatar.isNull() || radius <= 0.0) return;
    p.save();
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::SmoothPixmapTransform, true);
    p.setPen(Qt::NoPen);
    p.setBrush(Qt::white);
    p.drawEllipse(centre, radius * 1.18, radius * 1.18);

    const QRectF circleRect(centre.x() - radius, centre.y() - radius, 2.0 * radius, 2.0 * radius);
    QPainterPath clip;
    clip.addEllipse(circleRect);
    p.setClipPath(clip);
    const int targetSide = qMax(1, qRound(2.0 * radius));
    const QImage scaled = avatar.scaled(targetSide, targetSide, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
    const QRectF sourceRect((scaled.width() - targetSide) / 2.0, (scaled.height() - targetSide) / 2.0, targetSide, targetSide);
    p.drawImage(circleRect, scaled, sourceRect);
    p.setClipping(false);

    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(QColor(0, 0, 0, 32), qMax(1.0, radius * 0.04)));
    p.drawEllipse(circleRect);
    p.restore();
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
    if (!entry.badge.isNull() && entry.badgeShape == QrImageProvider::BadgeShape::Circle) {
        const QPointF centre((quiet + entry.dim / 2.0) * cell, (quiet + entry.dim / 2.0) * cell);
        drawCircularAvatarBadge(p, entry.badge, centre, entry.dim * cell * 0.125);
    } else {
        drawBrandBadge(p, cell, quiet, entry.dim);
    }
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

QImage trimLogoMargins(const QImage& source) {
    const QImage img = source.convertToFormat(QImage::Format_ARGB32);
    int minX = img.width();
    int minY = img.height();
    int maxX = -1;
    int maxY = -1;
    for (int y = 0; y < img.height(); ++y) {
        const auto* line = reinterpret_cast<const QRgb*>(img.constScanLine(y));
        for (int x = 0; x < img.width(); ++x) {
            const QRgb px = line[x];
            if (qAlpha(px) >= 20 && (qRed(px) < 245 || qGreen(px) < 245 || qBlue(px) < 245)) {
                minX = qMin(minX, x);
                minY = qMin(minY, y);
                maxX = qMax(maxX, x);
                maxY = qMax(maxY, y);
            }
        }
    }
    if (maxX < minX || maxY < minY) return source;
    return img.copy(minX, minY, maxX - minX + 1, maxY - minY + 1);
}

void drawCenterBadge(QPainter& p, const QImage& badge, qreal cell, int quiet, int dim) {
    if (badge.isNull()) return;
    const QImage trimmed = trimLogoMargins(badge);
    const qreal matrixSide = dim * cell;
    const QPointF centre((quiet + dim / 2.0) * cell, (quiet + dim / 2.0) * cell);
    const qreal maxW = matrixSide * 0.34;
    const qreal maxH = matrixSide * 0.20;
    const qreal minW = matrixSide * 0.20;
    const qreal minH = matrixSide * 0.14;
    const qreal padX = matrixSide * 0.025;
    const qreal padY = matrixSide * 0.018;
    const QSizeF logoSize = QSizeF(trimmed.size()).scaled(QSizeF(maxW - 2.0 * padX, maxH - 2.0 * padY), Qt::KeepAspectRatio);
    const qreal pillW = qBound(minW, logoSize.width() + 2.0 * padX, maxW);
    const qreal pillH = qBound(minH, logoSize.height() + 2.0 * padY, maxH);
    const QRectF pillRect(centre.x() - pillW / 2.0, centre.y() - pillH / 2.0, pillW, pillH);
    const qreal halo = qMax(1.5, cell * 0.65);

    p.save();
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::SmoothPixmapTransform, true);
    p.setPen(Qt::NoPen);
    p.setBrush(Qt::white);
    p.drawRoundedRect(pillRect.adjusted(-halo, -halo, halo, halo), pillH * 0.28, pillH * 0.28, Qt::AbsoluteSize);
    p.setPen(QPen(QColor(0, 0, 0, 32), qMax(1.0, matrixSide * 0.004)));
    p.drawRoundedRect(pillRect, pillH * 0.22, pillH * 0.22, Qt::AbsoluteSize);
    const QRectF logoRect(centre.x() - logoSize.width() / 2.0, centre.y() - logoSize.height() / 2.0,
                          logoSize.width(), logoSize.height());
    p.drawImage(logoRect, trimmed.scaled(QSize(qMax(1, qRound(logoSize.width() * 2.0)),
                                               qMax(1, qRound(logoSize.height() * 2.0))),
                                         Qt::KeepAspectRatio, Qt::SmoothTransformation));
    p.restore();
}

}

QrImageProvider::QrImageProvider() : QQuickImageProvider(QQuickImageProvider::Image) {}

QString QrImageProvider::publish(int dim, const QList<bool>& modules, Style style, const QImage& badge, BadgeShape badgeShape) {
    if (dim <= 0 || modules.size() < qsizetype(dim) * dim) return {};
    QMutexLocker lock(&registryMutex());
    const QString key = QStringLiteral("qr%1").arg(++registryCounter());
    registry().insert(key, QrEntry{dim, modules, style, badge, badgeShape, {}});
    registryOrder().append(key);
    while (registryOrder().size() > kMaxEntries) registry().remove(registryOrder().takeFirst());
    return QStringLiteral("image://qr/%1").arg(key);
}

QString QrImageProvider::publishImage(const QImage& image, const QImage& badge, BadgeShape badgeShape) {
    if (image.isNull()) return {};
    QMutexLocker lock(&registryMutex());
    const QString key = QStringLiteral("qr%1").arg(++registryCounter());
    QrEntry entry;
    entry.badge = badge;
    entry.badgeShape = badgeShape;
    entry.raw = image;
    registry().insert(key, entry);
    registryOrder().append(key);
    while (registryOrder().size() > kMaxEntries) registry().remove(registryOrder().takeFirst());
    return QStringLiteral("image://qr/%1").arg(key);
}

QImage QrImageProvider::initialsAvatar(const QString& name, const QColor& fill, int diameter) {
    const int side = qMax(32, diameter);
    QImage image(side, side, QImage::Format_ARGB32_Premultiplied);
    image.fill(fill.isValid() ? fill : QColor(QStringLiteral("#1D4ED8")));
    const QStringList parts = name.trimmed().split(QLatin1Char(' '), Qt::SkipEmptyParts);
    QString letters;
    if (!parts.isEmpty()) {
        letters = firstGrapheme(parts.first());
        letters += firstGrapheme(parts.size() > 1 ? parts.last() : parts.first().sliced(letters.size()));
        letters = letters.toUpper();
    }
    if (!letters.isEmpty()) {
        QPainter p(&image);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.setRenderHint(QPainter::TextAntialiasing, true);
        QFont font;
        font.setBold(true);
        font.setPixelSize(qMax(12, qRound(side * 0.4)));
        p.setFont(font);
        p.setPen(Qt::white);
        p.drawText(QRectF(0, 0, side, side), Qt::AlignCenter, letters);
        p.end();
    }
    return image;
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
        QImage scaled = entry.raw.scaled(pixels, pixels, Qt::KeepAspectRatio, Qt::SmoothTransformation)
                            .convertToFormat(QImage::Format_ARGB32_Premultiplied);
        if (!entry.badge.isNull()) {
            QPainter p(&scaled);
            drawCircularAvatarBadge(p, entry.badge, QPointF(scaled.width() / 2.0, scaled.height() / 2.0),
                                    qMin(scaled.width(), scaled.height()) * 0.115);
            p.end();
        }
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
    if (!entry.badge.isNull()) {
        if (entry.badgeShape == BadgeShape::Circle) {
            drawCircularAvatarBadge(p, entry.badge, QPointF((quiet + entry.dim / 2.0) * cell, (quiet + entry.dim / 2.0) * cell),
                                    entry.dim * cell * 0.125);
        } else {
            drawCenterBadge(p, entry.badge, cell, quiet, entry.dim);
        }
    }
    p.end();
    if (size) *size = image.size();
    return image;
}

}

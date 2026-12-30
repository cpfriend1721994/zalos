// SPDX-License-Identifier: MIT
#include "avatar_image_ops.h"

#include "base/image_paint.h"
#include "media/media_utils.h"

#include <QIODevice>
#include <QImageReader>
#include <QMutex>
#include <QMutexLocker>
#include <QPainter>
#include <QPainterPath>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <memory>
#include <vector>

namespace Zalos::Core::Platform::AvatarImageOps {

QImage decodeScaled(QIODevice* device, const QSize& targetSize, bool circular, QString* errorOut) {
    if (errorOut) errorOut->clear();
    if (!device) return {};
    QImageReader reader(device);
    reader.setAutoTransform(true);
    if (!reader.canRead() || !Media::MediaUtils::isAllowedImageFormat(reader.format())) {
        if (errorOut) *errorOut = QStringLiteral("not a decodable image");
        return {};
    }
    const QSize orig = reader.size();
    if (orig.isValid() && (orig.width() <= 0 || orig.height() <= 0)) {
        if (errorOut) *errorOut = QStringLiteral("not a decodable image");
        return {};
    }
    if (orig.isValid() && (orig.width() > 16384 || orig.height() > 16384
                           || qint64(orig.width()) * qint64(orig.height()) > 64LL * 1024 * 1024)) {
        if (errorOut) *errorOut = QStringLiteral("image too large");
        return {};
    }
    if (orig.isValid() && orig.width() > 0 && orig.height() > 0) {
        if (circular) {
            const int d = qMax(8, targetSize.width());
            const int minSide = qMin(orig.width(), orig.height());
            if (minSide > d) {
                reader.setScaledSize(orig.scaled(d, d, Qt::KeepAspectRatioByExpanding));
            }
        } else {
            const int maxW = qMin(targetSize.width() > 0 ? targetSize.width() : 2048, 4096);
            const int maxH = qMin(targetSize.height() > 0 ? targetSize.height() : qMax(maxW * 4, 2048), 4096);
            if (orig.width() > maxW || orig.height() > maxH) {
                QSize scaled = orig.scaled(maxW, maxH, Qt::KeepAspectRatio);
                scaled.setWidth(qMax(1, scaled.width()));
                scaled.setHeight(qMax(1, scaled.height()));
                reader.setScaledSize(scaled);
            }
        }
    }
    const QByteArray format = reader.format().toLower();
    const bool fullDecode = orig.isValid() && qint64(orig.width()) * qint64(orig.height()) > 16LL * 1024 * 1024
        && format != "jpeg" && format != "jpg";
    static QMutex bigDecodeMutex;
    std::unique_ptr<QMutexLocker<QMutex>> bigDecode;
    if (fullDecode) bigDecode = std::make_unique<QMutexLocker<QMutex>>(&bigDecodeMutex);
    const QImage img = reader.read();
    bigDecode.reset();
    if (img.isNull() && errorOut && errorOut->isEmpty()) {
        *errorOut = reader.error() == QImageReader::InvalidDataError ? QStringLiteral("not a decodable image")
                                                                    : reader.errorString();
    }
    return img;
}

QImage makeCircular(const QImage& source, int diameter) {
    const int d = qMax(8, diameter);
    const int side = qMin(source.width(), source.height());
    const QRectF srcRect((source.width() - side) / 2.0, (source.height() - side) / 2.0, side, side);

    QImage out(d, d, QImage::Format_ARGB32_Premultiplied);
    out.fill(Qt::transparent);
    paintOnImage(out, [&](QPainter& painter) {
        painter.setRenderHint(QPainter::Antialiasing, true);
        painter.setRenderHint(QPainter::SmoothPixmapTransform, true);
        QPainterPath clip;
        clip.addEllipse(QRectF(0, 0, d, d));
        painter.setClipPath(clip);
        painter.drawImage(QRectF(0, 0, d, d), source, srcRect);
    });
    return out;
}

qreal readableTintAlpha(const QImage& source, QRgb tint, qreal contrast) {
    const QImage image = source.format() == QImage::Format_ARGB32_Premultiplied
                             ? source
                             : source.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    const auto grayOf = [](double luminance) {
        const double c = qBound(0.0, luminance, 1.0);
        return 255.0 * (c <= 0.0031308 ? 12.92 * c : 1.055 * std::pow(c, 1.0 / 2.4) - 0.055);
    };
    const qreal ratio = qMax<qreal>(1.0, contrast);
    const double lightTextMaxGray = grayOf(1.05 / ratio - 0.05);
    const double darkTextMinGray = grayOf(ratio * 0.06 - 0.05);
    const auto gray = [](QRgb px) { return 0.2126 * qRed(px) + 0.7152 * qGreen(px) + 0.0722 * qBlue(px); };
    std::array<uint32_t, 256> hist{};
    uint64_t total = 0;
    for (int y = 0; y < image.height(); y += 2) {
        const auto* row = reinterpret_cast<const QRgb*>(image.constScanLine(y));
        for (int x = 0; x < image.width(); x += 2) {
            const QRgb px = row[x];
            if (qAlpha(px) == 0) continue;
            const int bin = qBound(0, qRound(gray(qUnpremultiply(px))), 255);
            ++hist[static_cast<size_t>(bin)];
            ++total;
        }
    }
    if (total == 0) return 0.0;
    const auto quantile = [&hist, total](double q) -> double {
        const uint64_t target = static_cast<uint64_t>(q * double(total - 1));
        uint64_t seen = 0;
        for (size_t i = 0; i < 256; ++i) {
            seen += hist[i];
            if (seen > target) return double(i);
        }
        return 255.0;
    };
    const double surface = gray(tint);
    if (surface < 128.0) {
        const double bright = quantile(0.9);
        if (bright <= lightTextMaxGray) return 0.0;
        return qBound(0.0, (bright - lightTextMaxGray) / qMax(1.0, bright - surface), 1.0);
    }
    const double dark = quantile(0.1);
    if (dark >= darkTextMinGray) return 0.0;
    return qBound(0.0, (darkTextMinGray - dark) / qMax(1.0, surface - dark), 1.0);
}

void boxBlur(QImage& image, int radius) {
    if (image.isNull() || radius <= 0) return;
    if (image.format() != QImage::Format_ARGB32_Premultiplied) image = image.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    const int w = image.width();
    const int h = image.height();
    const int r = qMin(radius, qMax(w, h));
    const int span = 2 * r + 1;
    std::vector<QRgb> line(size_t(qMax(w, h)));
    const auto pass = [&](QRgb* base, int count, int stride) {
        for (int i = 0; i < count; ++i) line[size_t(i)] = base[qsizetype(i) * stride];
        quint32 sum[4] = {0, 0, 0, 0};
        const auto add = [&](QRgb px, int sign) {
            sum[0] += quint32(sign * qAlpha(px));
            sum[1] += quint32(sign * qRed(px));
            sum[2] += quint32(sign * qGreen(px));
            sum[3] += quint32(sign * qBlue(px));
        };
        const auto at = [&](int i) { return line[size_t(qBound(0, i, count - 1))]; };
        for (int i = -r; i <= r; ++i) add(at(i), 1);
        for (int i = 0; i < count; ++i) {
            base[qsizetype(i) * stride] = qRgba(int(sum[1] / quint32(span)), int(sum[2] / quint32(span)),
                                               int(sum[3] / quint32(span)), int(sum[0] / quint32(span)));
            add(at(i + r + 1), 1);
            add(at(i - r), -1);
        }
    };
    auto* bits = reinterpret_cast<QRgb*>(image.bits());
    const int stride = int(image.bytesPerLine() / sizeof(QRgb));
    for (int iter = 0; iter < 3; ++iter) {
        for (int y = 0; y < h; ++y) pass(bits + qsizetype(y) * stride, w, 1);
        for (int x = 0; x < w; ++x) pass(bits + x, h, stride);
    }
}

QImage makeRounded(const QImage& source, const QSize& targetSize, int radius, bool topOnly,
                   bool crop, const QSize& boxSize, int blur, QRgb tint, int tintContrast) {
    if (source.isNull()) return {};
    const int maxW = qMin(targetSize.width() > 0 ? targetSize.width() : 2048, 2048);
    const int maxH = qMin(targetSize.height() > 0 ? targetSize.height()
                                                  : (targetSize.width() > 0 ? qMax(targetSize.width() * 4, 2048) : 2048),
                          2048);

    QImage drawSource = source;
    QRectF srcRect(0, 0, source.width(), source.height());
    int outW = source.width();
    int outH = source.height();
    qreal rPx = qreal(radius);

    if (crop) {
        const QSize base = (boxSize.width() > 0 && boxSize.height() > 0) ? boxSize : source.size();
        const QSize fitted = (targetSize.width() > 0 || targetSize.height() > 0)
            ? base.scaled(maxW, maxH, Qt::KeepAspectRatio)
            : base;
        outW = qBound(8, fitted.width(), 2048);
        outH = qBound(8, fitted.height(), 2048);
        const qreal dstAspect = qreal(outW) / qreal(outH);
        const qreal srcAspect = qreal(source.width()) / qreal(qMax(1, source.height()));
        if (srcAspect > dstAspect) {
            const qreal cropW = source.height() * dstAspect;
            srcRect = QRectF((source.width() - cropW) / 2.0, 0.0, cropW, source.height());
        } else if (srcAspect < dstAspect) {
            const qreal cropH = source.width() / dstAspect;
            srcRect = QRectF(0.0, (source.height() - cropH) / 2.0, source.width(), cropH);
        }
        if (boxSize.width() > 0) {
            rPx = qreal(radius) * (qreal(outW) / qreal(boxSize.width()));
        }
    } else {
        if (drawSource.width() > maxW || drawSource.height() > maxH) {
            drawSource = drawSource.scaled(maxW, maxH, Qt::KeepAspectRatio, Qt::SmoothTransformation);
        }
        outW = qMax(1, drawSource.width());
        outH = qMax(1, drawSource.height());
        srcRect = QRectF(0, 0, outW, outH);
        if (boxSize.width() > 0 && boxSize.height() > 0) {
            rPx = qreal(radius) * qMax(qreal(outW) / qreal(boxSize.width()), qreal(outH) / qreal(boxSize.height()));
        }
    }

    rPx = qBound<qreal>(0.0, rPx, qMin(outW, outH) / 2.0);
    if (blur > 0 || qAlpha(tint) > 0) {
        QImage flat(outW, outH, QImage::Format_ARGB32_Premultiplied);
        flat.fill(Qt::transparent);
        {
            QPainter flatPainter(&flat);
            flatPainter.setRenderHint(QPainter::SmoothPixmapTransform, true);
            flatPainter.drawImage(QRectF(0, 0, outW, outH), drawSource, srcRect);
        }
        if (blur > 0) {
            const qreal scale = boxSize.width() > 0 ? qreal(outW) / qreal(boxSize.width()) : 1.0;
            boxBlur(flat, qBound(1, int(std::lround(blur * scale)), 128));
        }
        if (qAlpha(tint) > 0) {
            const qreal maxAlpha = qAlpha(tint) / 255.0;
            const qreal alpha = tintContrast > 0 ? qMin(maxAlpha, readableTintAlpha(flat, tint, tintContrast / 10.0)) : maxAlpha;
            if (alpha > 0.0) {
                QPainter tintPainter(&flat);
                tintPainter.fillRect(QRectF(0, 0, outW, outH), QColor(qRed(tint), qGreen(tint), qBlue(tint), qRound(alpha * 255.0)));
            }
        }
        drawSource = flat;
        srcRect = QRectF(0, 0, outW, outH);
    }
    if (rPx <= 0.0) {
        if (crop && (srcRect.size() != QSizeF(drawSource.size()) || outW != drawSource.width() || outH != drawSource.height())) {
            QImage out(outW, outH, QImage::Format_ARGB32_Premultiplied);
            out.fill(Qt::transparent);
            paintOnImage(out, [&](QPainter& painter) {
                painter.setRenderHint(QPainter::SmoothPixmapTransform, true);
                painter.drawImage(QRectF(0, 0, outW, outH), drawSource, srcRect);
            });
            return out;
        }
        return drawSource;
    }

    QImage out(outW, outH, QImage::Format_ARGB32_Premultiplied);
    out.fill(Qt::transparent);
    paintOnImage(out, [&](QPainter& painter) {
        painter.setRenderHint(QPainter::Antialiasing, true);
        painter.setRenderHint(QPainter::SmoothPixmapTransform, true);
        QPainterPath clip;
        if (topOnly) {
            const qreal d = rPx * 2.0;
            clip.moveTo(0.0, outH);
            clip.lineTo(0.0, rPx);
            clip.arcTo(QRectF(0.0, 0.0, d, d), 180.0, -90.0);
            clip.lineTo(outW - rPx, 0.0);
            clip.arcTo(QRectF(outW - d, 0.0, d, d), 90.0, -90.0);
            clip.lineTo(outW, outH);
            clip.closeSubpath();
        } else {
            clip.addRoundedRect(QRectF(0.0, 0.0, outW, outH), rPx, rPx);
        }
        painter.setClipPath(clip);
        painter.drawImage(QRectF(0.0, 0.0, outW, outH), drawSource, srcRect);
    });
    return out;
}

}

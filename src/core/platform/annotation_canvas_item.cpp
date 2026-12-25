#include "annotation_canvas_item.h"

#include "avatar_image_provider.h"
#include "media/media_utils.h"
#include "network/guarded_network_access_manager.h"
#include "network/safe_network_access_manager.h"
#include "network/timeouts.h"
#include "network/url_policy.h"
#include "core/platform/memory_tuning.h"

#include <QBuffer>
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <QLineF>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPainter>
#include <QPen>
#include <QPolygonF>
#include <QQuickWindow>
#include <QSaveFile>
#include <QThreadPool>
#include <QTransform>
#include <QUrl>

#include <cmath>
#include <functional>
#include <memory>

namespace Zalos::Core::Platform {

namespace {

using StrokeData = AnnotationCanvasItem::StrokeData;

constexpr qint64 kMaxExportBytes = 64LL * 1024 * 1024;
constexpr qint64 kMaxExportPixels = 64LL * 1024 * 1024;
constexpr int kMaxExportSide = 8192;
constexpr int kMaxSourceSide = 16384;

StrokeData snapshotStroke(const Views::AnnotationStroke* stroke, const QFont& textFont) {
    StrokeData out;
    if (!stroke) return out;
    out.color = QColor(stroke->color());
    if (!out.color.isValid()) out.color = QColor(0xFF, 0x3B, 0x30);
    const QString type = stroke->type();
    if (type == QLatin1String("pen")) {
        out.kind = StrokeData::Kind::Pen;
        const int n = stroke->pointCount();
        out.points.reserve(n);
        for (int i = 0; i < n; ++i) {
            out.points.append(QPointF(stroke->pointX(i), stroke->pointY(i)));
        }
    } else if (type == QLatin1String("rect")) {
        out.kind = StrokeData::Kind::Rect;
        out.rect = QRectF(stroke->x(), stroke->y(), stroke->w(), stroke->h());
    } else if (type == QLatin1String("arrow")) {
        out.kind = StrokeData::Kind::Arrow;
        out.p1 = QPointF(stroke->x1(), stroke->y1());
        out.p2 = QPointF(stroke->x2(), stroke->y2());
    } else if (type == QLatin1String("text")) {
        out.kind = StrokeData::Kind::Text;
        out.text = stroke->text();
        out.p1 = QPointF(stroke->x(), stroke->y());
        out.textFont = textFont;
    }
    return out;
}

void drawStroke(QPainter& painter, const StrokeData& s) {
    if (s.kind == StrokeData::Kind::Invalid) return;
    const QPen pen(s.color, 3.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    switch (s.kind) {
    case StrokeData::Kind::Pen:
        if (s.points.size() > 1) {
            painter.setPen(pen);
            painter.setBrush(Qt::NoBrush);
            painter.drawPolyline(s.points.constData(), int(s.points.size()));
        }
        break;
    case StrokeData::Kind::Rect:
        if (s.rect.width() > 0.0 || s.rect.height() > 0.0) {
            painter.setPen(pen);
            painter.setBrush(Qt::NoBrush);
            painter.drawRect(s.rect);
        }
        break;
    case StrokeData::Kind::Arrow: {
        if (QLineF(s.p1, s.p2).length() < 1.0) break;
        painter.setPen(pen);
        painter.setBrush(Qt::NoBrush);
        painter.drawLine(s.p1, s.p2);
        constexpr qreal kHeadLength = 14.0;
        constexpr qreal kHalfAngle = 3.14159265358979323846 / 6.0;
        const qreal angle = std::atan2(s.p2.y() - s.p1.y(), s.p2.x() - s.p1.x());
        QPolygonF head;
        head.reserve(3);
        head << s.p2
             << QPointF(s.p2.x() - kHeadLength * std::cos(angle - kHalfAngle),
                        s.p2.y() - kHeadLength * std::sin(angle - kHalfAngle))
             << QPointF(s.p2.x() - kHeadLength * std::cos(angle + kHalfAngle),
                        s.p2.y() - kHeadLength * std::sin(angle + kHalfAngle));
        painter.setPen(Qt::NoPen);
        painter.setBrush(s.color);
        painter.drawPolygon(head);
        break;
    }
    case StrokeData::Kind::Text:
        if (!s.text.isEmpty()) {
            painter.setFont(s.textFont);
            painter.setPen(s.color);
            painter.setBrush(Qt::NoBrush);
            painter.drawText(s.p1, s.text);
        }
        break;
    case StrokeData::Kind::Invalid:
        break;
    }
}

QString resolveLocalSourcePath(const QString& sourceUrl, bool* isRemoteHttp) {
    if (isRemoteHttp) *isRemoteHttp = false;
    const QUrl url(sourceUrl);
    if (url.isLocalFile()) return url.toLocalFile();
    if (url.scheme() == QLatin1String("qrc")) return QLatin1Char(':') + url.path();
    if (sourceUrl.startsWith(QLatin1String(":/"))) return sourceUrl;
    if (url.scheme().isEmpty() && QFileInfo::exists(sourceUrl)) return sourceUrl;
    if (url.scheme().compare(QLatin1String("http"), Qt::CaseInsensitive) == 0
        || url.scheme().compare(QLatin1String("https"), Qt::CaseInsensitive) == 0) {
        if (isRemoteHttp) *isRemoteHttp = true;
        const QString archived = AvatarImageProvider::resolveLocalMedia(sourceUrl);
        if (!archived.isEmpty() && QFileInfo::exists(archived)) return archived;
        const QString hashHex = QString::fromLatin1(
            QCryptographicHash::hash(url.toEncoded(), QCryptographicHash::Md5).toHex());
        const QString cached = AvatarImageProvider::cacheDirectory() + QLatin1Char('/') + hashHex;
        if (QFileInfo::exists(cached)) return cached;
    }
    return {};
}

QImage decodeImageFromDevice(QIODevice* device, bool enforceAllowedFormat) {
    if (!device) return {};
    QImageReader reader(device);
    reader.setAutoTransform(true);
    if (!reader.canRead()) return {};
    if (enforceAllowedFormat && !Media::MediaUtils::isAllowedImageFormat(reader.format())) return {};
    const QSize size = reader.size();
    if (size.isValid() && (size.width() <= 0 || size.height() <= 0
                           || size.width() > kMaxSourceSide || size.height() > kMaxSourceSide
                           || qint64(size.width()) * qint64(size.height()) > kMaxExportPixels)) {
        return {};
    }
    return reader.read();
}

bool compositeAndSave(const QImage& loadedBase,
                      const QVector<StrokeData>& strokes,
                      const QSizeF& itemSize,
                      qreal rotationAngle,
                      const QString& outputPath) {
    if (loadedBase.isNull() || outputPath.isEmpty()) return false;
    int outW = loadedBase.width();
    int outH = loadedBase.height();
    if (outW <= 0 || outH <= 0) return false;

    if (itemSize.width() > 1.0 && itemSize.height() > 1.0) {
        const int minW = qRound(itemSize.width());
        const int minH = qRound(itemSize.height());
        if (outW < minW || outH < minH) {
            const QSize upscaled = loadedBase.size().scaled(minW, minH, Qt::KeepAspectRatio);
            outW = qBound(1, upscaled.width(), kMaxExportSide);
            outH = qBound(1, upscaled.height(), kMaxExportSide);
        }
    }
    if (qint64(outW) * qint64(outH) > kMaxExportPixels) {
        const QSize bounded = QSize(outW, outH).scaled(kMaxExportSide, kMaxExportSide, Qt::KeepAspectRatio);
        outW = qMax(1, bounded.width());
        outH = qMax(1, bounded.height());
    }

    QImage canvas(outW, outH, QImage::Format_ARGB32_Premultiplied);
    if (canvas.isNull()) return false;
    canvas.fill(Qt::transparent);

    QPainter painter(&canvas);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setRenderHint(QPainter::TextAntialiasing, true);
    painter.setRenderHint(QPainter::SmoothPixmapTransform, true);
    painter.drawImage(QRectF(0.0, 0.0, outW, outH), loadedBase);
    if (!strokes.isEmpty()) {
        if (itemSize.width() > 0.0 && itemSize.height() > 0.0) {
            painter.scale(qreal(outW) / itemSize.width(), qreal(outH) / itemSize.height());
        }
        for (const StrokeData& s : strokes) {
            drawStroke(painter, s);
        }
    }
    painter.end();

    const int normAngle = ((qRound(rotationAngle) % 360) + 360) % 360;
    if (normAngle != 0) {
        canvas = canvas.transformed(QTransform().rotate(normAngle), Qt::SmoothTransformation);
        if (canvas.isNull()) return false;
    }

    const QFileInfo fi(outputPath);
    QDir().mkpath(fi.absolutePath());
    QSaveFile out(outputPath);
    if (!out.open(QIODevice::WriteOnly)) return false;
    if (!canvas.save(&out, "PNG") || !out.commit()) {
        out.cancelWriting();
        return false;
    }
    QFile::setPermissions(outputPath, QFile::ReadOwner | QFile::WriteOwner);
    return true;
}

void postToGui(const std::function<void()>& fn) {
    QObject* app = QCoreApplication::instance();
    if (!app || QCoreApplication::closingDown()) return;
    QMetaObject::invokeMethod(app, fn, Qt::QueuedConnection);
}

void deliverExportResult(const QPointer<AnnotationCanvasItem>& self,
                         quint64 gen,
                         quint64 currentGen,
                         const QString& action,
                         const QString& outputPath,
                         const QString& destinationUrl,
                         bool ok,
                         const std::function<void()>& onComplete) {
    if (!self || gen != currentGen) {
        if (self) onComplete();
        if (ok && action == QLatin1String("compose")) QFile::remove(outputPath);
        return;
    }
    onComplete();
    emit self->exportFinished(action, outputPath, destinationUrl, ok);
}

}

AnnotationCanvasItem::AnnotationCanvasItem(QQuickItem* parent)
    : QQuickPaintedItem(parent),
      m_textFont(QStringLiteral("sans-serif")) {
    setOpaquePainting(false);
    setRenderTarget(QQuickPaintedItem::Image);
    setAntialiasing(true);
    m_textFont.setBold(true);
    m_textFont.setPixelSize(16);
}

AnnotationCanvasItem::~AnnotationCanvasItem() {
    ++m_cancelGen;
}

void AnnotationCanvasItem::setStrokes(Zalos::Core::Views::AnnotationStrokes* strokes) {
    if (m_strokes == strokes) return;
    if (m_strokes) disconnect(m_strokes, nullptr, this, nullptr);
    m_strokes = strokes;
    if (m_strokes) {
        connect(m_strokes, &Views::AnnotationStrokes::changed, this, [this]() {
            m_backingDirty = true;
            update();
        });
    }
    m_backingDirty = true;
    emit strokesChanged();
    update();
}

void AnnotationCanvasItem::setActiveStroke(Zalos::Core::Views::AnnotationStroke* stroke) {
    if (m_activeStroke == stroke) return;
    if (m_activeStroke) disconnect(m_activeStroke, nullptr, this, nullptr);
    m_activeStroke = stroke;
    if (m_activeStroke) {
        connect(m_activeStroke, &Views::AnnotationStroke::changed, this, [this]() {
            update();
        });
    }
    emit activeStrokeChanged();
    update();
}

void AnnotationCanvasItem::geometryChange(const QRectF& newGeometry, const QRectF& oldGeometry) {
    QQuickPaintedItem::geometryChange(newGeometry, oldGeometry);
    if (newGeometry.size() != oldGeometry.size()) {
        m_backingDirty = true;
        update();
    }
}

void AnnotationCanvasItem::itemChange(ItemChange change, const ItemChangeData& value) {
    QQuickPaintedItem::itemChange(change, value);
    if (change == ItemVisibleHasChanged && !value.boolValue) {
        m_backingImage = QImage();
        m_backingLogicalSize = QSizeF();
        m_backingDirty = true;
    } else if (change == ItemSceneChange || change == ItemDevicePixelRatioHasChanged) {
        m_backingDirty = true;
        update();
    }
}

QVector<StrokeData> AnnotationCanvasItem::snapshotStrokes() const {
    QVector<StrokeData> snapshot;
    if (!m_strokes) return snapshot;
    const int n = m_strokes->count();
    snapshot.reserve(n);
    for (int i = 0; i < n; ++i) {
        if (const auto* stroke = m_strokes->at(i)) {
            snapshot.append(snapshotStroke(stroke, m_textFont));
        }
    }
    return snapshot;
}

void AnnotationCanvasItem::rebuildBackingImage(const QSize& pixelSize, const QSizeF& logicalSize, qreal dpr) {
    if (!m_strokes || m_strokes->count() == 0 || pixelSize.isEmpty()
        || logicalSize.width() <= 0.0 || logicalSize.height() <= 0.0) {
        m_backingImage = QImage();
        m_backingLogicalSize = QSizeF();
        m_backingDpr = dpr;
        m_backingDirty = false;
        return;
    }

    if (m_backingImage.size() != pixelSize || m_backingImage.format() != QImage::Format_ARGB32_Premultiplied) {
        m_backingImage = QImage(pixelSize, QImage::Format_ARGB32_Premultiplied);
    }
    if (m_backingImage.isNull()) {
        m_backingDirty = false;
        return;
    }
    m_backingImage.fill(Qt::transparent);

    QPainter cachePainter(&m_backingImage);
    cachePainter.setRenderHint(QPainter::Antialiasing, true);
    cachePainter.setRenderHint(QPainter::TextAntialiasing, true);
    cachePainter.setRenderHint(QPainter::SmoothPixmapTransform, true);
    cachePainter.scale(qreal(pixelSize.width()) / logicalSize.width(),
                       qreal(pixelSize.height()) / logicalSize.height());

    const int n = m_strokes->count();
    for (int i = 0; i < n; ++i) {
        if (const auto* stroke = m_strokes->at(i)) {
            drawStroke(cachePainter, snapshotStroke(stroke, m_textFont));
        }
    }
    cachePainter.end();

    m_backingLogicalSize = logicalSize;
    m_backingDpr = dpr;
    m_backingDirty = false;
}

void AnnotationCanvasItem::paint(QPainter* painter) {
    if (!painter) return;
    const qreal w = width();
    const qreal h = height();
    if (w <= 0.0 || h <= 0.0) return;

    const qreal dpr = window() ? qMax<qreal>(1.0, window()->effectiveDevicePixelRatio()) : 1.0;
    const QSize targetPx(qMax(1, static_cast<int>(std::ceil(w * dpr))),
                         qMax(1, static_cast<int>(std::ceil(h * dpr))));
    const int committedCount = m_strokes ? m_strokes->count() : 0;

    if (committedCount == 0) {
        if (!m_backingImage.isNull()) {
            m_backingImage = QImage();
            m_backingLogicalSize = QSizeF();
        }
        m_backingDirty = false;
    } else {
        const bool sizeChanged = m_backingImage.isNull()
                                 || m_backingImage.size() != targetPx
                                 || !qFuzzyCompare(m_backingDpr, dpr)
                                 || !qFuzzyCompare(m_backingLogicalSize.width(), w)
                                 || !qFuzzyCompare(m_backingLogicalSize.height(), h);
        if (m_backingDirty || sizeChanged) {
            rebuildBackingImage(targetPx, QSizeF(w, h), dpr);
        }
        if (!m_backingImage.isNull()) {
            painter->setRenderHint(QPainter::SmoothPixmapTransform, true);
            painter->drawImage(QRectF(0.0, 0.0, w, h), m_backingImage);
        }
    }

    if (m_activeStroke) {
        painter->setRenderHint(QPainter::Antialiasing, true);
        painter->setRenderHint(QPainter::TextAntialiasing, true);
        drawStroke(*painter, snapshotStroke(m_activeStroke, m_textFont));
    }
}

void AnnotationCanvasItem::beginExport() {
    const bool wasExporting = m_inFlightExports > 0;
    ++m_inFlightExports;
    if (!wasExporting) emit exportingChanged();
}

void AnnotationCanvasItem::completeExport() {
    if (m_inFlightExports > 0) --m_inFlightExports;
    if (m_inFlightExports == 0) emit exportingChanged();
}

void AnnotationCanvasItem::cancelPendingExports() {
    ++m_cancelGen;
}

void AnnotationCanvasItem::exportAnnotatedImage(const QString& action,
                                                const QString& sourceUrl,
                                                const QString& outputPath,
                                                const QString& destinationUrl,
                                                qreal rotationAngle) {
    if (sourceUrl.isEmpty() || outputPath.isEmpty()) {
        emit exportFinished(action, outputPath, destinationUrl, false);
        return;
    }

    const QVector<StrokeData> snapshot = snapshotStrokes();
    beginExport();
    const quint64 gen = m_cancelGen;
    const QSizeF itemSize(width(), height());
    const QPointer<AnnotationCanvasItem> self(this);

    QThreadPool::globalInstance()->start(
        [self, gen, action, sourceUrl, outputPath, destinationUrl, snapshot, itemSize, rotationAngle]() {
            const Zalos::Core::Platform::ThreadHeapRelease heapRelease;
            bool isRemoteHttp = false;
            const QString localPath = resolveLocalSourcePath(sourceUrl, &isRemoteHttp);
            if (!localPath.isEmpty()) {
                QFile file(localPath);
                bool ok = false;
                if (file.open(QIODevice::ReadOnly)) {
                    const QImage base = decodeImageFromDevice(&file, isRemoteHttp);
                    ok = compositeAndSave(base, snapshot, itemSize, rotationAngle, outputPath);
                }
                postToGui([self, gen, action, outputPath, destinationUrl, ok]() {
                    deliverExportResult(self, gen, self ? self->m_cancelGen : 0, action, outputPath, destinationUrl, ok,
                                        [self]() { self->completeExport(); });
                });
                return;
            }

            if (isRemoteHttp && Network::UrlPolicy::isWebUrl(QUrl(sourceUrl))) {
                postToGui([self, gen, action, sourceUrl, outputPath, destinationUrl, snapshot, itemSize, rotationAngle]() {
                    if (!self) return;
                    if (gen != self->m_cancelGen) {
                        self->completeExport();
                        return;
                    }
                    self->fetchRemoteAndExport(gen, action, sourceUrl, outputPath, destinationUrl,
                                               snapshot, itemSize, rotationAngle);
                });
                return;
            }

            postToGui([self, gen, action, outputPath, destinationUrl]() {
                deliverExportResult(self, gen, self ? self->m_cancelGen : 0, action, outputPath, destinationUrl, false,
                                    [self]() { self->completeExport(); });
            });
        });
}

void AnnotationCanvasItem::fetchRemoteAndExport(quint64 gen,
                                                const QString& action,
                                                const QString& sourceUrl,
                                                const QString& outputPath,
                                                const QString& destinationUrl,
                                                const QVector<StrokeData>& snapshot,
                                                const QSizeF& itemSize,
                                                qreal rotationAngle) {
    if (!m_nam) {
        m_nam = new Network::SafeNetworkAccessManager(this);
        m_nam->setTransferTimeout(Network::Timeouts::kMediaTransferMs);
    }

    const QPointer<AnnotationCanvasItem> self(this);
    const QUrl url(sourceUrl);
    Network::startGuardedGet(
        [self](const QUrl& target) -> QNetworkReply* {
            if (!self || !self->m_nam) return nullptr;
            QNetworkRequest req(target);
            req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
            req.setAttribute(QNetworkRequest::Http2AllowedAttribute, false);
            req.setHeader(
                QNetworkRequest::UserAgentHeader,
                QStringLiteral("Mozilla/5.0 (X11; Linux x86_64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/130.0.0.0 Safari/537.36"));
            req.setRawHeader("Referer", "https://chat.zalo.me/");
            req.setRawHeader("Accept", "image/avif,image/webp,image/apng,image/*,*/*;q=0.8");
            return self->m_nam->get(req);
        },
        url, 0,
        [self, gen, action, outputPath, destinationUrl, snapshot, itemSize, rotationAngle](QNetworkReply* reply) {
            if (!self || gen != self->m_cancelGen) {
                reply->abort();
                reply->deleteLater();
                if (self) self->completeExport();
                return;
            }
            auto tooLarge = std::make_shared<bool>(false);
            QObject::connect(reply, &QNetworkReply::downloadProgress, reply, [reply, tooLarge](qint64 got, qint64 total) {
                if (*tooLarge) return;
                if (got > kMaxExportBytes || (total > 0 && total > kMaxExportBytes)) {
                    *tooLarge = true;
                    reply->abort();
                }
            });
            QObject::connect(reply, &QNetworkReply::readyRead, reply, [reply, tooLarge]() {
                if (!*tooLarge && reply->bytesAvailable() > kMaxExportBytes) {
                    *tooLarge = true;
                    reply->abort();
                }
            });
            QObject::connect(reply, &QNetworkReply::finished, reply,
                             [self, reply, tooLarge, gen, action, outputPath, destinationUrl, snapshot, itemSize, rotationAngle]() {
                reply->deleteLater();
                if (!self) return;
                if (gen != self->m_cancelGen) {
                    self->completeExport();
                    return;
                }
                if (*tooLarge || reply->bytesAvailable() > kMaxExportBytes || reply->error() != QNetworkReply::NoError) {
                    self->completeExport();
                    emit self->exportFinished(action, outputPath, destinationUrl, false);
                    return;
                }
                const QByteArray bytes = reply->readAll();
                if (bytes.isEmpty() || bytes.size() > kMaxExportBytes) {
                    self->completeExport();
                    emit self->exportFinished(action, outputPath, destinationUrl, false);
                    return;
                }
                QThreadPool::globalInstance()->start(
                    [self, gen, action, outputPath, destinationUrl, snapshot, itemSize, rotationAngle, bytes]() {
                        const Zalos::Core::Platform::ThreadHeapRelease heapRelease;
                        QBuffer buf;
                        buf.setData(bytes);
                        bool ok = false;
                        if (buf.open(QIODevice::ReadOnly)) {
                            const QImage base = decodeImageFromDevice(&buf, true);
                            ok = compositeAndSave(base, snapshot, itemSize, rotationAngle, outputPath);
                        }
                        postToGui([self, gen, action, outputPath, destinationUrl, ok]() {
                            deliverExportResult(self, gen, self ? self->m_cancelGen : 0, action, outputPath, destinationUrl, ok,
                                                [self]() { self->completeExport(); });
                        });
                    });
            });
        },
        [self, gen, action, outputPath, destinationUrl](const QString&, QNetworkReply::NetworkError) {
            if (!self) return;
            self->completeExport();
            if (gen != self->m_cancelGen) return;
            emit self->exportFinished(action, outputPath, destinationUrl, false);
        });
}

}

#include "annotation_canvas_item.h"

#include "platform/avatar_image_provider.h"
#include "platform/theme_manager.h"
#include "media/media_utils.h"
#include "network/guarded_network_access_manager.h"
#include "network/safe_network_access_manager.h"
#include "base/timeouts.h"
#include "base/url_policy.h"
#include "core/base/memory_tuning.h"

#include <QBuffer>
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QCursor>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFont>
#include <QFontMetricsF>
#include <QImageReader>
#include <QLineF>
#include <QMouseEvent>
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

#include <algorithm>
#include <cmath>
#include <functional>
#include <memory>
#include <utility>

namespace Zalos::Core::Views {

using Platform::AvatarImageProvider;
using Platform::ThemeManager;

namespace {

using StrokeData = AnnotationCanvasItem::StrokeData;

constexpr qint64 kMaxExportBytes = 64LL * 1024 * 1024;
constexpr qint64 kMaxExportPixels = 64LL * 1024 * 1024;
constexpr int kMaxExportSide = 8192;
constexpr int kMaxSourceSide = 16384;

std::optional<StrokeData::Kind> strokeKindFor(const QString& tool) {
    if (tool == QLatin1String("pen")) return StrokeData::Kind::Pen;
    if (tool == QLatin1String("rect")) return StrokeData::Kind::Rect;
    if (tool == QLatin1String("arrow")) return StrokeData::Kind::Arrow;
    return std::nullopt;
}

bool isRegionTool(const QString& tool) {
    return tool == QLatin1String("mosaic") || tool == QLatin1String("crop");
}

QColor strokeColorFor(const QString& hex) {
    const QColor color(hex);
    return color.isValid() ? color : QColor(0xFF, 0x3B, 0x30);
}

void drawStroke(QPainter& painter, const StrokeData& s, const QSizeF& target) {
    if (s.points.isEmpty() || s.frame.isEmpty()) return;
    const QPointF first = s.points.constFirst();
    const QPointF last = s.points.constLast();
    painter.save();
    painter.scale(target.width() / s.frame.width(), target.height() / s.frame.height());
    painter.setPen(QPen(s.color, 3.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    painter.setBrush(Qt::NoBrush);
    switch (s.kind) {
    case StrokeData::Kind::Pen:
        if (s.points.size() > 1) painter.drawPolyline(s.points.constData(), int(s.points.size()));
        break;
    case StrokeData::Kind::Rect:
        if (first != last) painter.drawRect(QRectF(first, last).normalized());
        break;
    case StrokeData::Kind::Arrow: {
        if (QLineF(first, last).length() < 1.0) break;
        painter.drawLine(first, last);
        constexpr qreal kHeadLength = 14.0;
        constexpr qreal kHalfAngle = 3.14159265358979323846 / 6.0;
        const qreal angle = std::atan2(last.y() - first.y(), last.x() - first.x());
        QPolygonF head;
        head.reserve(3);
        head << last
             << QPointF(last.x() - kHeadLength * std::cos(angle - kHalfAngle),
                        last.y() - kHeadLength * std::sin(angle - kHalfAngle))
             << QPointF(last.x() - kHeadLength * std::cos(angle + kHalfAngle),
                        last.y() - kHeadLength * std::sin(angle + kHalfAngle));
        painter.setPen(Qt::NoPen);
        painter.setBrush(s.color);
        painter.drawPolygon(head);
        break;
    }
    case StrokeData::Kind::Text: {
        QFont font(QStringLiteral("sans-serif"));
        font.setBold(true);
        font.setPixelSize(16);
        painter.setFont(font);
        painter.drawText(first, s.text);
        break;
    }
    }
    painter.restore();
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
    for (const StrokeData& s : strokes) drawStroke(painter, s, QSizeF(outW, outH));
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

}

AnnotationCanvasItem::AnnotationCanvasItem(QQuickItem* parent) : QQuickPaintedItem(parent) {
    setOpaquePainting(false);
    setRenderTarget(QQuickPaintedItem::Image);
    setAntialiasing(true);
    setAcceptTouchEvents(false);
}

AnnotationCanvasItem::~AnnotationCanvasItem() {
    ++m_cancelGen;
}

void AnnotationCanvasItem::setScreenshot(Platform::ScreenshotService* service) {
    if (m_screenshot == service) return;
    cancelDrag();
    if (m_screenshot) disconnect(m_screenshot->annotations(), nullptr, this, nullptr);
    m_screenshot = service;
    if (service) {
        releaseBackingImage();
        const auto* shapes = service->annotations();
        const auto repaint = [this]() { update(); };
        connect(shapes, &Platform::ScreenshotAnnotationModel::stateChanged, this, repaint);
        connect(shapes, &Platform::ScreenshotAnnotationModel::placementChanged, this, repaint);
        connect(shapes, &QAbstractItemModel::dataChanged, this, repaint);
        connect(shapes, &QAbstractItemModel::rowsInserted, this, repaint);
        connect(shapes, &QAbstractItemModel::rowsRemoved, this, repaint);
        connect(shapes, &QAbstractItemModel::modelReset, this, repaint);
    }
    updateDrawing();
    emit screenshotChanged();
    update();
}

void AnnotationCanvasItem::setAnnotating(bool value) {
    if (m_annotating == value) return;
    m_annotating = value;
    updateDrawing();
    emit annotatingChanged();
}

void AnnotationCanvasItem::setTool(const QString& value) {
    if (m_tool == value) return;
    cancelDrag();
    m_tool = value;
    updateDrawing();
    emit toolChanged();
}

void AnnotationCanvasItem::setStrokeColor(const QString& value) {
    if (m_strokeColor == value) return;
    m_strokeColor = value;
    emit strokeColorChanged();
}

void AnnotationCanvasItem::updateDrawing() {
    const bool active = m_screenshot ? m_tool != QLatin1String("none") : m_annotating;
    if (active) setCursor(m_tool == QLatin1String("text") ? Qt::IBeamCursor : Qt::CrossCursor);
    else unsetCursor();
    if (m_drawing == active) return;
    if (!active) cancelDrag();
    m_drawing = active;
    setAcceptedMouseButtons(active ? Qt::LeftButton : Qt::NoButton);
    emit drawingChanged();
}

void AnnotationCanvasItem::mousePressEvent(QMouseEvent* event) {
    if (!usable()) return;
    setKeepMouseGrab(true);
    if (m_tool == QLatin1String("text")) {
        m_textAnchor = event->position();
        m_textFrame = size();
        emit textRequested();
        return;
    }
    const QPointF pos = normalized(event->position());
    if (m_screenshot) {
        if (isRegionTool(m_tool)) {
            m_drag = Drag::Region;
            m_regionStart = QPointF(std::clamp(pos.x(), 0.0, 1.0), std::clamp(pos.y(), 0.0, 1.0));
            m_regionEnd = m_regionStart;
        } else {
            m_drag = Drag::Shape;
            m_screenshot->annotations()->beginShape(m_tool, pos.x(), pos.y(), m_strokeColor);
        }
        return;
    }
    const std::optional<StrokeData::Kind> kind = strokeKindFor(m_tool);
    if (!kind) return;
    m_drag = Drag::Stroke;
    m_activeStroke = StrokeData{*kind, strokeColorFor(m_strokeColor), size(), {event->position()}, {}};
    if (*kind != StrokeData::Kind::Pen) m_activeStroke->points.append(event->position());
}

void AnnotationCanvasItem::mouseMoveEvent(QMouseEvent* event) {
    if (m_drag == Drag::None || !usable()) return;
    const QPointF pos = normalized(event->position());
    if (m_drag == Drag::Shape) {
        if (m_screenshot) m_screenshot->annotations()->extendShape(pos.x(), pos.y());
        return;
    }
    if (m_drag == Drag::Region) m_regionEnd = QPointF(std::clamp(pos.x(), 0.0, 1.0), std::clamp(pos.y(), 0.0, 1.0));
    else extendStroke(pos);
    update();
}

void AnnotationCanvasItem::extendStroke(const QPointF& pos) {
    if (!m_activeStroke) return;
    const QPointF point(pos.x() * m_activeStroke->frame.width(), pos.y() * m_activeStroke->frame.height());
    if (m_activeStroke->kind != StrokeData::Kind::Pen) {
        m_activeStroke->points.last() = point;
    } else if ((point - m_activeStroke->points.constLast()).manhattanLength() >= 2.0) {
        m_activeStroke->points.append(point);
    }
}

void AnnotationCanvasItem::mouseReleaseEvent(QMouseEvent*) {
    setKeepMouseGrab(false);
    switch (std::exchange(m_drag, Drag::None)) {
    case Drag::Region:
        finishRegion();
        break;
    case Drag::Shape:
        if (m_screenshot) m_screenshot->annotations()->endShape();
        break;
    case Drag::Stroke:
        if (m_activeStroke) m_strokes.append(*std::exchange(m_activeStroke, std::nullopt));
        strokesEdited();
        break;
    case Drag::None:
        break;
    }
}

void AnnotationCanvasItem::mouseUngrabEvent() {
    setKeepMouseGrab(false);
    cancelDrag();
}

void AnnotationCanvasItem::cancelDrag() {
    const Drag drag = std::exchange(m_drag, Drag::None);
    if (drag == Drag::None) return;
    m_activeStroke.reset();
    if (drag == Drag::Shape && m_screenshot) m_screenshot->annotations()->endShape();
    update();
}

void AnnotationCanvasItem::finishRegion() {
    const QRectF area = selection();
    update();
    if (!m_screenshot || area.width() * width() < 6.0 || area.height() * height() < 6.0) return;
    if (m_tool == QLatin1String("mosaic")) {
        m_screenshot->addMosaicRect(area.x(), area.y(), area.width(), area.height());
    } else {
        m_screenshot->applyCrop(area.x(), area.y(), area.width(), area.height());
        setTool(QStringLiteral("none"));
    }
}

void AnnotationCanvasItem::addText(const QString& text) {
    const QString note = text.trimmed();
    if (note.isEmpty() || m_textFrame.isEmpty()) return;
    if (m_screenshot) {
        auto* shapes = m_screenshot->annotations();
        shapes->beginShape(QStringLiteral("text"), m_textAnchor.x() / m_textFrame.width(),
                           m_textAnchor.y() / m_textFrame.height(), m_strokeColor);
        shapes->endShape(note);
        return;
    }
    m_strokes.append(StrokeData{StrokeData::Kind::Text, strokeColorFor(m_strokeColor), m_textFrame, {m_textAnchor}, note});
    strokesEdited();
}

void AnnotationCanvasItem::undo() {
    if (m_screenshot) {
        m_screenshot->undoEdit();
    } else if (!m_strokes.isEmpty()) {
        m_strokes.removeLast();
        strokesEdited();
    }
}

void AnnotationCanvasItem::clearStrokes() {
    if (m_drag == Drag::Stroke) cancelDrag();
    if (m_strokes.isEmpty()) return;
    m_strokes.clear();
    strokesEdited();
}

void AnnotationCanvasItem::strokesEdited() {
    m_backingDirty = true;
    emit strokeCountChanged();
    update();
}

void AnnotationCanvasItem::geometryChange(const QRectF& newGeometry, const QRectF& oldGeometry) {
    QQuickPaintedItem::geometryChange(newGeometry, oldGeometry);
    if (newGeometry.size() != oldGeometry.size()) update();
}

void AnnotationCanvasItem::itemChange(ItemChange change, const ItemChangeData& value) {
    QQuickPaintedItem::itemChange(change, value);
    if (change == ItemVisibleHasChanged && !value.boolValue) releaseBackingImage();
    else if (change == ItemSceneChange || change == ItemDevicePixelRatioHasChanged) update();
}

void AnnotationCanvasItem::releaseBackingImage() {
    m_backingImage = QImage();
    m_backingDirty = true;
}

void AnnotationCanvasItem::rebuildBackingImage(const QSize& pixelSize) {
    if (m_backingImage.size() != pixelSize) m_backingImage = QImage(pixelSize, QImage::Format_ARGB32_Premultiplied);
    m_backingDirty = false;
    if (m_backingImage.isNull()) return;
    m_backingImage.fill(Qt::transparent);
    QPainter painter(&m_backingImage);
    painter.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
    for (const StrokeData& s : std::as_const(m_strokes)) drawStroke(painter, s, QSizeF(pixelSize));
}

void AnnotationCanvasItem::paintSelection(QPainter& painter) const {
    const QRectF area = selection();
    const QRectF box = QRectF(area.x() * width(), area.y() * height(), area.width() * width(), area.height() * height()).toRect();
    if (box.width() <= 2.0 || box.height() <= 2.0) return;

    const ThemeManager* theme = ThemeManager::s_instance;
    const bool mosaic = m_tool == QLatin1String("mosaic");
    const qreal ratio = theme ? theme->uiScale() : 1.0;
    if (!mosaic) {
        const QColor scrim(0, 0, 0, 0x99);
        painter.fillRect(QRectF(0.0, 0.0, width(), box.top()), scrim);
        painter.fillRect(QRectF(0.0, box.bottom(), width(), height() - box.bottom()), scrim);
        painter.fillRect(QRectF(0.0, box.top(), box.left(), box.height()), scrim);
        painter.fillRect(QRectF(box.right(), box.top(), width() - box.right(), box.height()), scrim);
    }
    const QColor accent = theme ? theme->accentColor() : QColor(0x00, 0x68, 0xFF);
    const QColor warningTint = theme ? theme->warningTintColor() : QColor(0xF5, 0x9E, 0x0B, 51);
    painter.fillRect(box, mosaic ? warningTint : QColor(0x00, 0x68, 0xFF, 0x22));
    painter.setPen(QPen(mosaic ? QColor(0xF5, 0x9E, 0x0B) : accent, 2.0, Qt::SolidLine, Qt::SquareCap, Qt::MiterJoin));
    painter.setBrush(Qt::NoBrush);
    painter.drawRect(box.adjusted(1.0, 1.0, -1.0, -1.0));

    const QString sizeText = QStringLiteral("%1 × %2")
                                 .arg(std::max(1, qRound(area.width() * m_screenshot->imageWidth())))
                                 .arg(std::max(1, qRound(area.height() * m_screenshot->imageHeight())));
    QFont font;
    if (theme) font.setFamily(theme->systemFontFamily().isEmpty() ? theme->appFontFamily() : theme->systemFontFamily());
    font.setPixelSize(std::max(8, qRound(11.0 * ratio)));
    const QFontMetricsF metrics(font);
    const QSizeF labelSize(std::ceil(metrics.horizontalAdvance(sizeText)) + 10.0 * ratio, std::ceil(metrics.height()) + 4.0 * ratio);
    const qreal gap = 4.0 * ratio;
    const qreal x = std::max(0.0, std::min(box.left(), box.right() - labelSize.width()));
    const qreal y = box.top() > labelSize.height() + 6.0 * ratio ? box.top() - labelSize.height() - gap : box.top() + gap;
    const QRectF label(QPointF(x, y), labelSize);
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(0, 0, 0, 0xCC));
    painter.drawRoundedRect(label, gap, gap);
    painter.setPen(Qt::white);
    painter.setFont(font);
    painter.drawText(label, Qt::AlignCenter, sizeText);
}

void AnnotationCanvasItem::paint(QPainter* painter) {
    if (!painter) return;
    const qreal w = width();
    const qreal h = height();
    if (w <= 0.0 || h <= 0.0) return;

    if (m_screenshot) {
        const auto* shapes = m_screenshot->annotations();
        const QSize rs = shapes->renderedSize();
        if (rs.width() > 0 && rs.height() > 0) {
            painter->save();
            painter->scale(w / qreal(rs.width()), h / qreal(rs.height()));
            shapes->paintOnto(*painter, true);
            painter->restore();
        }
        if (m_drag == Drag::Region) paintSelection(*painter);
        return;
    }

    if (m_strokes.isEmpty()) {
        releaseBackingImage();
    } else {
        const qreal dpr = window() ? qMax<qreal>(1.0, window()->effectiveDevicePixelRatio()) : 1.0;
        const QSize pixelSize(qMax(1, static_cast<int>(std::ceil(w * dpr))),
                              qMax(1, static_cast<int>(std::ceil(h * dpr))));
        if (m_backingDirty || m_backingImage.size() != pixelSize) rebuildBackingImage(pixelSize);
        if (!m_backingImage.isNull()) {
            painter->setRenderHint(QPainter::SmoothPixmapTransform, true);
            painter->drawImage(QRectF(0.0, 0.0, w, h), m_backingImage);
        }
    }

    if (m_activeStroke) {
        painter->setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
        drawStroke(*painter, *m_activeStroke, QSizeF(w, h));
    }
}

void AnnotationCanvasItem::finishExport(const QPointer<AnnotationCanvasItem>& self, quint64 gen, const QString& action,
                                        const QString& outputPath, const QString& destinationUrl, bool ok) {
    if (self && gen == self->m_cancelGen) emit self->exportFinished(action, outputPath, destinationUrl, ok);
    else if (ok && action == QLatin1String("compose")) QFile::remove(outputPath);
}

void AnnotationCanvasItem::cancelPendingExports() {
    ++m_cancelGen;
}

bool AnnotationCanvasItem::copyEdited(const QString& sourceUrl, bool isVideo, const QString& outputPath, qreal rotationAngle) {
    if (m_screenshot) {
        m_screenshot->copyToClipboard();
        return true;
    }
    if (m_strokes.isEmpty() || isVideo) return false;
    exportAnnotatedImage(QStringLiteral("copy"), sourceUrl, outputPath, QString(), rotationAngle);
    return true;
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

    const QVector<StrokeData> snapshot = m_strokes;
    const quint64 gen = m_cancelGen;
    const QSizeF itemSize(width(), height());
    const QPointer<AnnotationCanvasItem> self(this);

    QThreadPool::globalInstance()->start(
        [self, gen, action, sourceUrl, outputPath, destinationUrl, snapshot, itemSize, rotationAngle]() {
            const Zalos::Core::ThreadHeapRelease heapRelease;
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
                    finishExport(self, gen, action, outputPath, destinationUrl, ok);
                });
                return;
            }

            if (isRemoteHttp && UrlPolicy::isWebUrl(QUrl(sourceUrl))) {
                postToGui([self, gen, action, sourceUrl, outputPath, destinationUrl, snapshot, itemSize, rotationAngle]() {
                    if (!self || gen != self->m_cancelGen) return;
                    self->fetchRemoteAndExport(gen, action, sourceUrl, outputPath, destinationUrl,
                                               snapshot, itemSize, rotationAngle);
                });
                return;
            }

            postToGui([self, gen, action, outputPath, destinationUrl]() {
                finishExport(self, gen, action, outputPath, destinationUrl, false);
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
        m_nam->setTransferTimeout(Timeouts::kMediaTransferMs);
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
                if (!self || gen != self->m_cancelGen) return;
                if (*tooLarge || reply->bytesAvailable() > kMaxExportBytes || reply->error() != QNetworkReply::NoError) {
                    emit self->exportFinished(action, outputPath, destinationUrl, false);
                    return;
                }
                const QByteArray bytes = reply->readAll();
                if (bytes.isEmpty() || bytes.size() > kMaxExportBytes) {
                    emit self->exportFinished(action, outputPath, destinationUrl, false);
                    return;
                }
                QThreadPool::globalInstance()->start(
                    [self, gen, action, outputPath, destinationUrl, snapshot, itemSize, rotationAngle, bytes]() {
                        const Zalos::Core::ThreadHeapRelease heapRelease;
                        QBuffer buf;
                        buf.setData(bytes);
                        bool ok = false;
                        if (buf.open(QIODevice::ReadOnly)) {
                            const QImage base = decodeImageFromDevice(&buf, true);
                            ok = compositeAndSave(base, snapshot, itemSize, rotationAngle, outputPath);
                        }
                        postToGui([self, gen, action, outputPath, destinationUrl, ok]() {
                            finishExport(self, gen, action, outputPath, destinationUrl, ok);
                        });
                    });
            });
        },
        [self, gen, action, outputPath, destinationUrl](const QString&, QNetworkReply::NetworkError) {
            if (!self || gen != self->m_cancelGen) return;
            emit self->exportFinished(action, outputPath, destinationUrl, false);
        });
}

}

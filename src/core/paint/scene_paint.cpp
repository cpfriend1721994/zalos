#include "scene_paint.h"
#include "base/image_paint.h"

#include "platform/icon_image_provider.h"
#include "platform/theme_manager.h"

#include <QCache>
#include <QFontMetricsF>
#include <QGuiApplication>
#include <QHash>
#include <QMutex>
#include <QMutexLocker>
#include <QPainter>
#include <QPainterPath>
#include <QQuickItem>
#include <QQuickWindow>
#include <QSGImageNode>
#include <QSGRectangleNode>
#include <QSGRendererInterface>
#include <QSGTextNode>
#include <QSGTexture>
#include <QTextOption>
#include <QtMath>

#include <algorithm>
#include <memory>
#include <utility>

namespace Zalos::Core::Paint::ScenePaint {

using Platform::IconImageProvider;
using Platform::ThemeManager;

namespace {

constexpr int kMaxBoxCacheKiB = 256;
constexpr qsizetype kFirstTexturePrune = 128;
constexpr qreal kSliceFromPixels = 6000.0;
constexpr qreal kSliceFromPixelsUneven = 24000.0;

struct TextureRefNode : QSGNode {
    std::shared_ptr<QSGTexture> texture;
    explicit TextureRefNode(std::shared_ptr<QSGTexture> tex) : texture(std::move(tex)) {}
};

using TextureMap = QHash<qint64, std::weak_ptr<QSGTexture>>;

struct WindowTextureCache {
    TextureMap byKey;
    qsizetype pruneAt{kFirstTexturePrune};
    bool hooked{false};
};

QMutex& textureMutex() {
    static QMutex mutex;
    return mutex;
}

QHash<QQuickWindow*, WindowTextureCache>& windowTextureCaches() {
    static QHash<QQuickWindow*, WindowTextureCache> caches;
    return caches;
}

void forgetWindowTextures(QQuickWindow* window) {
    QMutexLocker lock(&textureMutex());
    const auto it = windowTextureCaches().find(window);
    if (it == windowTextureCaches().end()) return;
    it->byKey.clear();
    it->pruneAt = kFirstTexturePrune;
}

void forgetWindow(QQuickWindow* window) {
    QMutexLocker lock(&textureMutex());
    windowTextureCaches().remove(window);
}

void pruneTextures(WindowTextureCache& cache) {
    if (cache.byKey.size() < cache.pruneAt) return;
    cache.byKey.removeIf([](TextureMap::iterator entry) { return entry->expired(); });
    cache.pruneAt = qMax(kFirstTexturePrune, cache.byKey.size() * 2);
}

std::shared_ptr<QSGTexture> acquireTexture(QQuickWindow* window, const QImage& image) {
    const qint64 key = image.cacheKey();
    {
        QMutexLocker lock(&textureMutex());
        WindowTextureCache& cache = windowTextureCaches()[window];
        if (!cache.hooked) {
            cache.hooked = true;
            QObject::connect(window, &QQuickWindow::sceneGraphInvalidated, window,
                             [window]() { forgetWindowTextures(window); }, Qt::DirectConnection);
            QObject::connect(window, &QObject::destroyed, window,
                             [window]() { forgetWindow(window); }, Qt::DirectConnection);
        }
        if (std::shared_ptr<QSGTexture> live = cache.byKey.value(key).lock()) return live;
    }
    QSGTexture* raw = window->createTextureFromImage(
        image, QQuickWindow::CreateTextureOptions(QQuickWindow::TextureHasAlphaChannel) | QQuickWindow::TextureCanUseAtlas);
    if (!raw) return {};
    std::shared_ptr<QSGTexture> shared(raw);
    QMutexLocker lock(&textureMutex());
    const auto it = windowTextureCaches().find(window);
    if (it != windowTextureCaches().end()) {
        pruneTextures(*it);
        it->byKey.insert(key, shared);
    }
    return shared;
}

QMutex& boxMutex() {
    static QMutex mutex;
    return mutex;
}

struct BoxKey {
    int pixelWidth{0};
    int pixelHeight{0};
    qint64 width{0};
    qint64 height{0};
    qint64 dpr{0};
    qint64 radius{0};
    qint64 borderWidth{0};
    QRgb fill{0};
    QRgb border{0};
    bool squareTop{false};

    bool operator==(const BoxKey&) const = default;
};

size_t qHash(const BoxKey& key, size_t seed = 0) {
    return qHashMulti(seed, key.pixelWidth, key.pixelHeight, key.width, key.height, key.dpr, key.radius, key.borderWidth,
                      key.fill, key.border, key.squareTop);
}

qint64 milli(qreal value) {
    return qRound64(value * 1000.0);
}

QCache<BoxKey, QImage>& boxCache() {
    static QCache<BoxKey, QImage> cache(kMaxBoxCacheKiB);
    return cache;
}

qreal anchorHalf(qreal length) {
    return (int(length) % 2 != 0 ? length + 1.0 : length) / 2.0;
}

bool wholeRatio(qreal dpr) {
    return qFuzzyCompare(dpr, qreal(qRound(dpr)));
}

bool softwareRenderer(QQuickWindow* window) {
    return window && window->rendererInterface()
           && window->rendererInterface()->graphicsApi() == QSGRendererInterface::Software;
}

QImage solidPixelImage(const QColor& color) {
    const BoxKey key{.fill = color.rgba()};
    {
        QMutexLocker lock(&boxMutex());
        if (const QImage* cached = boxCache().object(key)) return *cached;
    }
    QImage image(1, 1, QImage::Format_ARGB32_Premultiplied);
    image.fill(color);
    {
        QMutexLocker lock(&boxMutex());
        boxCache().insert(key, new QImage(image), 1);
    }
    return image;
}

QSGImageNode* appendTexture(QSGNode* parent, QQuickWindow* window, QSGTexture* texture, const QRectF& source, const QRectF& rect) {
    QSGImageNode* node = window->createImageNode();
    node->setOwnsTexture(false);
    node->setTexture(texture);
    node->setFiltering(QSGTexture::Linear);
    node->setSourceRect(source);
    node->setRect(rect);
    parent->appendChildNode(node);
    return node;
}

void addSlicedBox(QSGNode* parent, QQuickWindow* window, const QRectF& rect, const BoxStyle& style, qreal corner, qreal dpr) {
    const qreal ring = style.border.alpha() > 0 ? style.borderWidth : 0.0;
    const qreal across = rect.width() - 2.0 * corner;
    const qreal down = rect.height() - 2.0 * corner;
    const qreal lap = wholeRatio(dpr) || corner <= 0.0 ? 0.0 : 1.0 / dpr;
    const auto wide = [lap](const QRectF& part) { return part.adjusted(-lap, 0.0, lap, 0.0); };
    const auto tall = [lap](const QRectF& part) { return part.adjusted(0.0, -lap, 0.0, lap); };
    addFill(parent, window, wide(QRectF(rect.x() + corner, rect.y() + ring, across, corner - ring)), style.fill);
    addFill(parent, window, wide(QRectF(rect.x() + corner, rect.bottom() - corner, across, corner - ring)), style.fill);
    addFill(parent, window, tall(QRectF(rect.x() + ring, rect.y() + corner, rect.width() - 2.0 * ring, down)), style.fill);
    if (ring > 0.0) {
        addFill(parent, window, wide(QRectF(rect.x() + corner, rect.y(), across, ring)), style.border);
        addFill(parent, window, wide(QRectF(rect.x() + corner, rect.bottom() - ring, across, ring)), style.border);
        addFill(parent, window, tall(QRectF(rect.x(), rect.y() + corner, ring, down)), style.border);
        addFill(parent, window, tall(QRectF(rect.right() - ring, rect.y() + corner, ring, down)), style.border);
    }
    if (corner <= 0.0) return;
    const QImage disc = boxImage(QSizeF(2.0 * corner, 2.0 * corner), style, dpr);
    const std::shared_ptr<QSGTexture> texture = acquireTexture(window, disc);
    if (!texture) return;
    const QSizeF half = QSizeF(disc.size()) / 2.0;
    for (int i = 0; i < 4; ++i) {
        const bool right = i % 2 != 0;
        const bool bottom = i > 1;
        QSGImageNode* node = appendTexture(
            parent, window, texture.get(), QRectF(QPointF(right ? half.width() : 0.0, bottom ? half.height() : 0.0), half),
            QRectF(right ? rect.right() - corner : rect.x(), bottom ? rect.bottom() - corner : rect.y(), corner, corner));
        if (i == 0) node->appendChildNode(new TextureRefNode(texture));
    }
}

}

bool nativeText() {
    return QQuickWindow::textRenderType() == QQuickWindow::NativeTextRendering;
}

TextLine::TextLine(const QString& text, const QFont& font, qreal maxWidth, Qt::TextElideMode elide) {
    QString line = text;
    line.replace(QLatin1Char('\n'), QLatin1Char(' '));
    line.replace(QLatin1Char('\r'), QLatin1Char(' '));
    QTextOption option(Qt::AlignLeft | Qt::AlignTop);
    option.setWrapMode(QTextOption::NoWrap);
    option.setUseDesignMetrics(!nativeText());
    m_layout.setCacheEnabled(true);
    m_layout.setFont(font);
    m_layout.setTextOption(option);
    m_naturalWidth = qCeil(shape(line));
    m_width = m_naturalWidth;
    if (maxWidth < 0.0 || m_naturalWidth <= maxWidth) return;
    m_elided = true;
    m_width = qMin(maxWidth, qreal(qCeil(shape(QFontMetricsF(font).elidedText(line, elide, maxWidth)))));
}

qreal TextLine::shape(const QString& text) {
    m_layout.setText(text);
    m_layout.beginLayout();
    QTextLine line = m_layout.createLine();
    qreal natural = 0.0;
    if (line.isValid()) {
        line.setLineWidth(INT_MAX);
        line.setPosition(QPointF(0.0, 0.0));
        natural = line.naturalTextWidth();
        m_height = qCeil(line.height());
    }
    m_layout.endLayout();
    return natural;
}

qreal uiScale() {
    return ThemeManager::s_instance ? ThemeManager::s_instance->uiScale() : 1.0;
}

int dp(int px) {
    return px <= 0 ? 0 : qMax(1, qRound(px * uiScale()));
}

int textPx(Platform::TextSize size) {
    return Platform::scaledTextPx(size, uiScale());
}

int textPx(Platform::TextRole role) {
    return Platform::scaledTextPx(role, uiScale());
}

static std::function<void(const QFont&)>& fontProbe() {
    static std::function<void(const QFont&)> probe;
    return probe;
}

void setFontProbeForTesting(std::function<void(const QFont&)> probe) {
    fontProbe() = std::move(probe);
}

QFont uiFont(int pixelSize, QFont::Weight weight) {
    QFont font;
    if (const auto* theme = ThemeManager::s_instance) {
        const QString family = theme->systemFontFamily();
        font.setFamily(family.isEmpty() ? theme->appFontFamily() : family);
    }
    font.setPixelSize(qMax(1, pixelSize));
    font.setWeight(weight);
    if (fontProbe()) fontProbe()(font);
    return font;
}

QFont textFont(Platform::TextRole role, QFont::Weight weight) {
    return uiFont(textPx(role), weight);
}

qreal pixelRatio(const QQuickItem* item) {
    const qreal ratio = item && item->window() ? item->window()->effectiveDevicePixelRatio()
                                               : (qApp ? qApp->devicePixelRatio() : 1.0);
    return ratio > 0.0 ? ratio : 1.0;
}

QPointF snapPosition(const QPointF& position, qreal dpr) {
    const qreal ratio = dpr > 0.0 ? dpr : 1.0;
    return {qRound(position.x() * ratio) / ratio, qRound(position.y() * ratio) / ratio};
}

QPointF snapPosition(QQuickWindow* window, const QPointF& position) {
    const qreal ratio = window ? window->effectiveDevicePixelRatio() : (qApp ? qApp->devicePixelRatio() : 1.0);
    return snapPosition(position, ratio);
}

QPointF centered(const QRectF& area, const QSizeF& size) {
    return {area.x() + anchorHalf(area.width()) - anchorHalf(size.width()),
            area.y() + anchorHalf(area.height()) - anchorHalf(size.height())};
}

QColor blend(const QColor& from, const QColor& to, qreal progress) {
    if (progress <= 0.0) return from;
    if (progress >= 1.0) return to;
    const auto mix = [progress](int a, int b) { return qRound(a + (b - a) * progress); };
    return QColor(mix(from.red(), to.red()), mix(from.green(), to.green()), mix(from.blue(), to.blue()), mix(from.alpha(), to.alpha()));
}

QImage iconImage(const QString& name, const QColor& color, bool filled, int sizePx) {
    if (name == QLatin1String("dot")) return dotImage(QColor(Qt::transparent), color, 1000, sizePx);
    return IconImageProvider::renderIcon(name, color, filled, QSize(sizePx, sizePx));
}

QImage dotImage(const QColor& ring, const QColor& fill, int innerPermille, int sizePx) {
    return IconImageProvider::renderDot(ring, fill, innerPermille, QSize(sizePx, sizePx));
}

static QPainterPath boxPath(const QRectF& rect, qreal radius, bool squareTop) {
    QPainterPath path;
    if (!squareTop) {
        path.addRoundedRect(rect, radius, radius);
        return path;
    }
    const qreal side = radius * 2.0;
    path.moveTo(rect.topLeft());
    path.lineTo(rect.topRight());
    path.arcTo(QRectF(rect.right() - side, rect.bottom() - side, side, side), 0.0, -90.0);
    path.arcTo(QRectF(rect.left(), rect.bottom() - side, side, side), -90.0, -90.0);
    path.closeSubpath();
    return path;
}

QImage boxImage(const QSizeF& size, const BoxStyle& style, qreal dpr) {
    const QSize pixels(qMax(1, qCeil(size.width() * dpr)), qMax(1, qCeil(size.height() * dpr)));
    const BoxKey key{.pixelWidth = pixels.width(), .pixelHeight = pixels.height(), .width = milli(size.width()),
                     .height = milli(size.height()), .dpr = milli(dpr), .radius = milli(style.radius),
                     .borderWidth = milli(style.borderWidth), .fill = style.fill.rgba(), .border = style.border.rgba(),
                     .squareTop = style.squareTop};
    {
        QMutexLocker lock(&boxMutex());
        if (const QImage* cached = boxCache().object(key)) return *cached;
    }
    QImage image(pixels, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    paintOnImage(image, [&](QPainter& painter) {
        painter.setRenderHint(QPainter::Antialiasing, true);
        painter.scale(dpr, dpr);
        const qreal border = style.borderWidth > 0.0 && style.border.alpha() > 0 ? style.borderWidth : 0.0;
        const QRectF outline = QRectF(QPointF(0.0, 0.0), size).adjusted(border / 2.0, border / 2.0, -border / 2.0, -border / 2.0);
        const qreal radius = qBound<qreal>(0.0, style.radius - border / 2.0, qMin(outline.width(), outline.height()) / 2.0);
        if (border > 0.0 && style.border.alpha() < 255) {
            painter.setPen(Qt::NoPen);
            painter.setBrush(style.fill);
            painter.drawPath(boxPath(QRectF(QPointF(0.0, 0.0), size).adjusted(border, border, -border, -border), qMax(0.0, radius - border / 2.0),
                                     style.squareTop));
            painter.setBrush(Qt::NoBrush);
        } else {
            painter.setBrush(style.fill);
        }
        painter.setPen(border > 0.0 ? QPen(style.border, border) : QPen(Qt::NoPen));
        painter.drawPath(boxPath(outline, radius, style.squareTop));
    });
    const int cost = qMax(1, int(image.sizeInBytes() / 1024));
    if (cost <= kMaxBoxCacheKiB / 4) {
        QMutexLocker lock(&boxMutex());
        boxCache().insert(key, new QImage(image), cost);
    }
    return image;
}

QImage cutImage(const QImage& image, const QList<Cut>& cuts, const QRectF& area) {
    if (cuts.isEmpty() || image.isNull() || area.isEmpty()) return image;
    QImage open = image.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    paintOnImage(open, [&](QPainter& painter) {
        painter.setRenderHint(QPainter::Antialiasing, true);
        painter.setCompositionMode(QPainter::CompositionMode_DestinationOut);
        painter.setPen(Qt::NoPen);
        painter.setBrush(Qt::black);
        painter.scale(image.width() / area.width(), image.height() / area.height());
        painter.translate(-area.topLeft());
        for (const Cut& cut : cuts) painter.drawEllipse(cut.center, cut.radius, cut.radius);
    });
    return open;
}

void clearCaches() {
    QMutexLocker lock(&boxMutex());
    boxCache().clear();
}

int cachedBoxKiB() {
    QMutexLocker lock(&boxMutex());
    return int(boxCache().totalCost());
}

qsizetype liveTextureCountForTesting(QQuickWindow* window) {
    QMutexLocker lock(&textureMutex());
    const TextureMap textures = windowTextureCaches().value(window).byKey;
    return std::count_if(textures.cbegin(), textures.cend(), [](const std::weak_ptr<QSGTexture>& entry) { return !entry.expired(); });
}

void clearWindowTexturesForTesting(QQuickWindow* window) {
    forgetWindowTextures(window);
}

QSGImageNode* addImage(QSGNode* parent, QQuickWindow* window, const QImage& image, const QRectF& rect) {
    if (!parent || !window || image.isNull() || rect.isEmpty()) return nullptr;
    const std::shared_ptr<QSGTexture> texture = acquireTexture(window, image);
    if (!texture) return nullptr;
    QSGImageNode* node = appendTexture(parent, window, texture.get(), QRectF(QPointF(0.0, 0.0), QSizeF(image.size())), rect);
    node->appendChildNode(new TextureRefNode(texture));
    return node;
}

QSGImageNode* addCachedTexture(QSGNode* parent, QQuickWindow* window, qint64 imageCacheKey, const QSize& imageSize, const QRectF& rect) {
    if (!parent || !window || imageCacheKey == 0 || imageSize.isEmpty() || rect.isEmpty()) return nullptr;
    std::shared_ptr<QSGTexture> texture;
    {
        QMutexLocker lock(&textureMutex());
        const auto it = windowTextureCaches().constFind(window);
        if (it == windowTextureCaches().cend()) return nullptr;
        texture = it->byKey.value(imageCacheKey).lock();
    }
    if (!texture) return nullptr;
    QSGImageNode* node = appendTexture(parent, window, texture.get(), QRectF(QPointF(0.0, 0.0), QSizeF(imageSize)), rect);
    node->appendChildNode(new TextureRefNode(texture));
    return node;
}

QSGNode* addFill(QSGNode* parent, QQuickWindow* window, const QRectF& rect, const QColor& color) {
    if (!window || rect.isEmpty() || color.alpha() == 0) return nullptr;
    if (color.alpha() == 255 && softwareRenderer(window)) {
        if (QSGImageNode* node = addImage(parent, window, solidPixelImage(color), rect)) {
            node->setFiltering(QSGTexture::Nearest);
            return node;
        }
    }
    QSGRectangleNode* node = window->createRectangleNode();
    node->setRect(rect);
    node->setColor(color);
    parent->appendChildNode(node);
    return node;
}

void addBox(QSGNode* parent, QQuickWindow* window, const QRectF& rect, const BoxStyle& wanted, qreal dpr) {
    BoxStyle style = wanted;
    const bool bordered = style.borderWidth > 0.0 && style.border.alpha() > 0;
    style.borderWidth = bordered ? qMax(1, qRound(style.borderWidth * dpr)) / dpr : 0.0;
    const qreal corner = qCeil(qMax(style.radius, style.borderWidth));
    const bool even = wholeRatio(dpr);
    const bool sliceable = even || (style.fill.alpha() == 255 && (!bordered || style.border.alpha() == 255));
    if (sliceable && rect.width() * rect.height() * dpr * dpr > (even || style.sliceSmall ? kSliceFromPixels : kSliceFromPixelsUneven) && qMin(rect.width(), rect.height()) > 2.0 * corner) {
        addSlicedBox(parent, window, rect, style, corner, dpr);
        return;
    }
    const QImage image = boxImage(rect.size(), style, dpr);
    addImage(parent, window, image, QRectF(rect.topLeft(), QSizeF(image.size()) / dpr));
}

void addFadedBox(QSGNode* parent, QQuickWindow* window, const QRectF& rect, const BoxStyle& style, qreal dpr, qreal opacity) {
    auto* fade = new QSGOpacityNode;
    fade->setOpacity(opacity);
    addBox(fade, window, rect, style, dpr);
    parent->appendChildNode(fade);
}

void addIcon(QSGNode* parent, QQuickWindow* window, const QString& name, const QColor& color, const QRectF& rect, qreal dpr, bool filled) {
    if (name.isEmpty()) return;
    const qreal side = qMin(rect.width(), rect.height());
    addImage(parent, window, iconImage(name, color, filled, qMax(1, qRound(side * dpr))),
             QRectF(centered(rect, QSizeF(side, side)), QSizeF(side, side)));
}

QSGTextNode* createTextNode(QQuickWindow* window, const QColor& color) {
    QSGTextNode* node = window->createTextNode();
    node->setRenderType(nativeText() ? QSGTextNode::NativeRendering : QSGTextNode::QtRendering);
    node->setFiltering(QSGTexture::Linear);
    node->setColor(color);
    return node;
}

bool usesSoftwareImageText(QQuickWindow* window) {
    if (!softwareRenderer(window)) return false;
    const qreal dpr = window->effectiveDevicePixelRatio();
    return dpr > 0.0 && !qFuzzyIsNull(dpr - qFloor(dpr));
}

void addGlyphRuns(QSGNode* parent, QQuickWindow* window, QList<GlyphRunSpan> runs, const QRectF& bounds) {
    if (!window || runs.isEmpty()) return;
    QRectF padded = bounds;
    for (const GlyphRunSpan& span : runs) padded |= span.run.boundingRect().translated(span.position);
    padded = padded.adjusted(-1.0, -1.0, 1.0, 1.0);
    const qreal dpr = window->effectiveDevicePixelRatio();
    const int pxW = qMax(1, qCeil(padded.width() * dpr));
    const int pxH = qMax(1, qCeil(padded.height() * dpr));
    QImage img(pxW, pxH, QImage::Format_ARGB32_Premultiplied);
    img.setDevicePixelRatio(dpr);
    img.fill(Qt::transparent);
    QPainter painter(&img);
    painter.translate(-padded.topLeft());
    for (const GlyphRunSpan& span : runs) {
        painter.setPen(span.color);
        painter.drawGlyphRun(span.position, span.run);
    }
    painter.end();
    QSGTexture* texture = window->createTextureFromImage(img, QQuickWindow::TextureHasAlphaChannel);
    if (!texture) return;
    QSGImageNode* node = window->createImageNode();
    node->setTexture(texture);
    node->setOwnsTexture(true);
    node->setFiltering(QSGTexture::Linear);
    node->setRect(QRectF(padded.topLeft(), QSizeF(pxW / dpr, pxH / dpr)));
    parent->appendChildNode(node);
}

void addText(QSGNode* parent, QQuickWindow* window, const TextLine& line, const QPointF& position, const QColor& color) {
    const QPointF snapped = snapPosition(window, position);
    if (usesSoftwareImageText(window)) {
        const QList<QGlyphRun> raw = line.layout()->glyphRuns();
        QList<GlyphRunSpan> spans;
        spans.reserve(raw.size());
        for (const QGlyphRun& run : raw) spans.append({run, snapped, color});
        addGlyphRuns(parent, window, std::move(spans), QRectF(snapped, QSizeF(line.width(), line.height())));
        return;
    }
    QSGTextNode* node = createTextNode(window, color);
    node->addTextLayout(snapped, line.layout());
    parent->appendChildNode(node);
}

void addCenteredText(QSGNode* parent, QQuickWindow* window, const TextLine& line, const QRectF& area, const QColor& color) {
    addText(parent, window, line, centered(area, QSizeF(line.width(), line.height())), color);
}

void addPickMark(QSGNode* parent, QQuickWindow* window, const QRectF& mark, bool picked, qreal dpr) {
    const auto* theme = ThemeManager::s_instance;
    if (!theme) return;
    const QColor accent = theme->accentColor();
    addBox(parent, window, mark,
           {.fill = picked ? accent : theme->surfaceColor(),
            .radius = mark.width() / 2.0,
            .border = picked ? accent : theme->borderColor(),
            .borderWidth = 1.0}, dpr);
    if (!picked) return;
    const QSizeF side(dp(13), dp(13));
    addIcon(parent, window, QStringLiteral("check"), Qt::white, QRectF(centered(mark, side), side), dpr);
}

qreal lineHeight(const QFont& font) {
    return qCeil(QFontMetricsF(font).height());
}

}

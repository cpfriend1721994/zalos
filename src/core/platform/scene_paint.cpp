#include "scene_paint.h"

#include "icon_image_provider.h"
#include "theme_manager.h"

#include <QCache>
#include <QFontMetricsF>
#include <QGuiApplication>
#include <QMutex>
#include <QMutexLocker>
#include <QPainter>
#include <QQuickItem>
#include <QQuickWindow>
#include <QSGImageNode>
#include <QSGTextNode>
#include <QSGTexture>
#include <QTextOption>
#include <QUrl>
#include <QtMath>

namespace Zalos::Core::Platform::ScenePaint {

namespace {

constexpr int kMaxBoxCacheKiB = 256;

QMutex& boxMutex() {
    static QMutex mutex;
    return mutex;
}

QCache<QString, QImage>& boxCache() {
    static QCache<QString, QImage> cache(kMaxBoxCacheKiB);
    return cache;
}

QString encoded(const QColor& color) {
    return QString::fromLatin1(QUrl::toPercentEncoding(color.name(color.alpha() == 255 ? QColor::HexRgb : QColor::HexArgb)));
}

qreal anchorHalf(qreal length) {
    return (int(length) % 2 != 0 ? length + 1.0 : length) / 2.0;
}

bool nativeText() {
    return QQuickWindow::textRenderType() == QQuickWindow::NativeTextRendering;
}

}

TextLine::TextLine(const QString& text, const QFont& font, qreal maxWidth) {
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
    m_width = qMin(maxWidth, qreal(qCeil(shape(QFontMetricsF(font).elidedText(line, Qt::ElideRight, maxWidth)))));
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

int fontPx(int basePx, int minimumPx) {
    return qMax(minimumPx, qRound(basePx * uiScale()));
}

QFont uiFont(int pixelSize, QFont::Weight weight) {
    QFont font;
    if (const auto* theme = ThemeManager::s_instance) {
        const QString family = theme->systemFontFamily();
        font.setFamily(family.isEmpty() ? theme->appFontFamily() : family);
    }
    font.setPixelSize(qMax(1, pixelSize));
    font.setWeight(weight);
    return font;
}

qreal pixelRatio(const QQuickItem* item) {
    const qreal ratio = item && item->window() ? item->window()->effectiveDevicePixelRatio()
                                               : (qApp ? qApp->devicePixelRatio() : 1.0);
    return ratio > 0.0 ? ratio : 1.0;
}

QPointF centered(const QRectF& area, const QSizeF& size) {
    return {area.x() + anchorHalf(area.width()) - anchorHalf(size.width()),
            area.y() + anchorHalf(area.height()) - anchorHalf(size.height())};
}

QImage iconImage(const QString& name, const QColor& color, bool filled, int sizePx) {
    if (name == QLatin1String("dot")) return dotImage(QColor(Qt::transparent), color, 1000, sizePx);
    return IconImageProvider::render((filled ? QLatin1String("f/") : QLatin1String("s/")) + encoded(color) + QLatin1Char('/') + name,
                                     QSize(sizePx, sizePx));
}

QImage dotImage(const QColor& ring, const QColor& fill, int innerPermille, int sizePx) {
    return IconImageProvider::render(QStringLiteral("dot/%1/%2/%3").arg(encoded(ring), encoded(fill)).arg(innerPermille),
                                     QSize(sizePx, sizePx));
}

QImage boxImage(const QSizeF& size, const BoxStyle& style, qreal dpr) {
    const QSize pixels(qMax(1, qCeil(size.width() * dpr)), qMax(1, qCeil(size.height() * dpr)));
    const QString key = QStringLiteral("%1x%2:%3:%4:%5:%6:%7:%8")
                            .arg(size.width()).arg(size.height()).arg(dpr).arg(style.radius)
                            .arg(style.fill.rgba(), 0, 16).arg(style.border.rgba(), 0, 16).arg(style.borderWidth)
                            .arg(pixels.width());
    {
        QMutexLocker lock(&boxMutex());
        if (const QImage* cached = boxCache().object(key)) return *cached;
    }
    QImage image(pixels, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.scale(dpr, dpr);
    const qreal border = style.borderWidth > 0.0 && style.border.alpha() > 0 ? style.borderWidth : 0.0;
    const QRectF outline = QRectF(QPointF(0.0, 0.0), size).adjusted(border / 2.0, border / 2.0, -border / 2.0, -border / 2.0);
    const qreal radius = qBound<qreal>(0.0, style.radius - border / 2.0, qMin(outline.width(), outline.height()) / 2.0);
    painter.setPen(border > 0.0 ? QPen(style.border, border) : QPen(Qt::NoPen));
    painter.setBrush(style.fill);
    painter.drawRoundedRect(outline, radius, radius);
    painter.end();
    const int cost = qMax(1, int(image.sizeInBytes() / 1024));
    if (cost <= kMaxBoxCacheKiB / 4) {
        QMutexLocker lock(&boxMutex());
        boxCache().insert(key, new QImage(image), cost);
    }
    return image;
}

QSGImageNode* addImage(QSGNode* parent, QQuickWindow* window, const QImage& image, const QRectF& rect) {
    if (image.isNull() || rect.isEmpty()) return nullptr;
    QSGTexture* texture = window->createTextureFromImage(
        image, QQuickWindow::CreateTextureOptions(QQuickWindow::TextureHasAlphaChannel) | QQuickWindow::TextureCanUseAtlas);
    if (!texture) return nullptr;
    QSGImageNode* node = window->createImageNode();
    node->setOwnsTexture(true);
    node->setTexture(texture);
    node->setFiltering(QSGTexture::Linear);
    node->setSourceRect(QRectF(QPointF(0.0, 0.0), QSizeF(image.size())));
    node->setRect(rect);
    parent->appendChildNode(node);
    return node;
}

void addBox(QSGNode* parent, QQuickWindow* window, const QRectF& rect, const BoxStyle& style, qreal dpr) {
    const QImage image = boxImage(rect.size(), style, dpr);
    addImage(parent, window, image, QRectF(rect.topLeft(), QSizeF(image.size()) / dpr));
}

void addIcon(QSGNode* parent, QQuickWindow* window, const QString& name, const QColor& color, const QRectF& rect, qreal dpr) {
    if (name.isEmpty()) return;
    const qreal side = qMin(rect.width(), rect.height());
    addImage(parent, window, iconImage(name, color, true, qMax(1, qRound(side * dpr))),
             QRectF(centered(rect, QSizeF(side, side)), QSizeF(side, side)));
}

void addText(QSGNode* parent, QQuickWindow* window, const TextLine& line, const QPointF& position, const QColor& color) {
    QSGTextNode* node = window->createTextNode();
    node->setRenderType(nativeText() ? QSGTextNode::NativeRendering : QSGTextNode::QtRendering);
    node->setFiltering(QSGTexture::Linear);
    node->setColor(color);
    node->addTextLayout(position, line.layout());
    parent->appendChildNode(node);
}

}

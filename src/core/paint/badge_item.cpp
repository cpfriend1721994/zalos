#include "badge_item.h"

#include "scene_paint.h"
#include "platform/theme_manager.h"

#include <QSGNode>

namespace Zalos::Core::Paint {

using Platform::ThemeManager;

BadgeItem::BadgeItem(QQuickItem* parent) : QQuickItem(parent) {
    setFlag(ItemHasContents, true);
    if (auto* theme = ThemeManager::s_instance) {
        connect(theme, &ThemeManager::uiScaleChanged, this, &BadgeItem::relayout);
        connect(theme, &ThemeManager::systemFontFamilyChanged, this, &BadgeItem::relayout);
        connect(theme, &ThemeManager::themeColorsChanged, this, &QQuickItem::update);
    }
    relayout();
}

void BadgeItem::setCount(int count) {
    if (m_count == count) return;
    m_count = count;
    emit countChanged();
    relayout();
}

void BadgeItem::setBadgeSize(qreal size) {
    if (qFuzzyCompare(1.0 + m_size, 1.0 + size)) return;
    m_size = size;
    emit badgeSizeChanged();
    relayout();
}

void BadgeItem::setSidePadding(qreal padding) {
    if (qFuzzyCompare(1.0 + m_sidePadding, 1.0 + padding)) return;
    m_sidePadding = padding;
    emit sidePaddingChanged();
    relayout();
}

int BadgeItem::fontPixelSize() const {
    return m_fontPixelSize > 0 ? m_fontPixelSize : ScenePaint::fontPx(11, 8);
}

void BadgeItem::setFontPixelSize(int pixels) {
    if (m_fontPixelSize == pixels) return;
    m_fontPixelSize = pixels;
    emit fontChanged();
    relayout();
}

void BadgeItem::setFontWeight(int weight) {
    if (m_fontWeight == weight) return;
    m_fontWeight = weight;
    emit fontChanged();
    relayout();
}

void BadgeItem::setBorderColor(const QColor& color) {
    if (m_borderColor == color) return;
    m_borderColor = color;
    emit borderChanged();
    update();
}

void BadgeItem::setBorderWidth(qreal width) {
    if (qFuzzyCompare(1.0 + m_borderWidth, 1.0 + width)) return;
    m_borderWidth = width;
    emit borderChanged();
    update();
}

QString BadgeItem::label(int count) {
    return count > 99 ? QStringLiteral("99+") : QString::number(count);
}

QSizeF BadgeItem::sizeFor(int count, qreal size, qreal sidePadding, const QFont& font) {
    const int height = ScenePaint::dp(int(size));
    const ScenePaint::TextLine line(label(count), font);
    return {qMax<qreal>(height, line.width() + ScenePaint::dp(int(sidePadding * 2.0))), qreal(height)};
}

void BadgeItem::paint(QSGNode* parent, QQuickWindow* window, const QRectF& rect, int count, const QFont& font, qreal dpr,
                      const QColor& border, qreal borderWidth) {
    const auto* theme = ThemeManager::s_instance;
    ScenePaint::addBox(parent, window, rect,
                       {.fill = theme ? theme->badgeColor() : QColor(Qt::red), .radius = rect.height() / 2.0,
                        .border = border, .borderWidth = borderWidth}, dpr);
    const ScenePaint::TextLine line(label(count), font);
    ScenePaint::addText(parent, window, line, ScenePaint::centered(rect, QSizeF(line.width(), line.height())), Qt::white);
}

QFont BadgeItem::labelFont() const {
    return ScenePaint::uiFont(fontPixelSize(), QFont::Weight(m_fontWeight));
}

void BadgeItem::relayout() {
    const QSizeF size = sizeFor(m_count, m_size, m_sidePadding, labelFont());
    setImplicitSize(size.width(), size.height());
    update();
}

void BadgeItem::geometryChange(const QRectF& newGeometry, const QRectF& oldGeometry) {
    QQuickItem::geometryChange(newGeometry, oldGeometry);
    if (newGeometry.size() != oldGeometry.size()) update();
}

void BadgeItem::itemChange(ItemChange change, const ItemChangeData& value) {
    QQuickItem::itemChange(change, value);
    if (change == ItemDevicePixelRatioHasChanged || change == ItemSceneChange) update();
}

QSGNode* BadgeItem::updatePaintNode(QSGNode* oldNode, UpdatePaintNodeData*) {
    delete oldNode;
    if (m_count <= 0 || width() <= 0.0 || height() <= 0.0 || !window()) return nullptr;
    auto* root = new QSGNode;
    paint(root, window(), boundingRect(), m_count, labelFont(), ScenePaint::pixelRatio(this), m_borderColor, m_borderWidth);
    return root;
}

}

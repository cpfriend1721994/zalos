#include "icon_item.h"

#include "scene_paint.h"
#include "platform/theme_manager.h"

#include <QSGImageNode>
#include <QSGNode>

namespace Zalos::Core::Paint {

using Platform::ThemeManager;

IconItem::IconItem(QQuickItem* parent) : QQuickItem(parent) {
    setFlag(ItemHasContents, true);
    if (auto* theme = ThemeManager::s_instance) {
        connect(theme, &ThemeManager::uiScaleChanged, this, &IconItem::applyScaledSize);
    }
    applyScaledSize();
}

void IconItem::setName(const QString& name) {
    if (m_name == name) return;
    m_name = name;
    emit nameChanged();
    update();
}

void IconItem::setColor(const QColor& color) {
    if (m_color == color) return;
    m_color = color;
    emit colorChanged();
    update();
}

void IconItem::setIconSize(qreal size) {
    if (qFuzzyCompare(1.0 + m_size, 1.0 + size)) return;
    m_size = size;
    emit iconSizeChanged();
    applyScaledSize();
}

void IconItem::setFilled(bool filled) {
    if (m_filled == filled) return;
    m_filled = filled;
    emit filledChanged();
    update();
}

void IconItem::setScaleWithUi(bool scaleWithUi) {
    if (m_scaleWithUi == scaleWithUi) return;
    m_scaleWithUi = scaleWithUi;
    emit scaleWithUiChanged();
    applyScaledSize();
}

void IconItem::applyScaledSize() {
    const int scaled = m_scaleWithUi ? ScenePaint::dp(qRound(m_size)) : qMax(1, qRound(m_size));
    if (m_scaledSize == scaled) return;
    m_scaledSize = scaled;
    setImplicitSize(scaled, scaled);
    emit scaledSizeChanged();
    update();
}

void IconItem::geometryChange(const QRectF& newGeometry, const QRectF& oldGeometry) {
    QQuickItem::geometryChange(newGeometry, oldGeometry);
    if (newGeometry.size() != oldGeometry.size()) update();
}

void IconItem::itemChange(ItemChange change, const ItemChangeData& value) {
    QQuickItem::itemChange(change, value);
    if (change == ItemDevicePixelRatioHasChanged || change == ItemSceneChange) update();
}

QSGNode* IconItem::updatePaintNode(QSGNode* oldNode, UpdatePaintNodeData*) {
    delete oldNode;
    const qreal side = qMin(width(), height());
    if (m_name.isEmpty() || side <= 0.0 || m_scaledSize <= 0 || !window()) return nullptr;
    auto* root = new QSGNode;
    const int pixels = qMax(1, qRound(m_scaledSize * ScenePaint::pixelRatio(this)));
    ScenePaint::addImage(root, window(), ScenePaint::iconImage(m_name, m_color, m_filled, pixels),
                         QRectF(ScenePaint::centered(boundingRect(), QSizeF(side, side)), QSizeF(side, side)));
    return root;
}

}

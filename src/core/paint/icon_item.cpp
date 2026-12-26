#include "icon_item.h"

#include "scene_paint.h"

#include <QSGImageNode>
#include <QSGNode>

namespace Zalos::Core::Paint {

IconItem::IconItem(QQuickItem* parent) : DrawnItem(parent) {
    IconItem::measure();
}

void IconItem::measure() {
    const int scaled = m_scaleWithUi ? ScenePaint::dp(qRound(m_size)) : qMax(1, qRound(m_size));
    if (m_scaledSize == scaled) return;
    m_scaledSize = scaled;
    setImplicitSize(scaled, scaled);
    emit scaledSizeChanged();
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

#include "pressable_item.h"

#include "scene_paint.h"
#include "platform/theme_manager.h"
#include "platform/tooltip_controller.h"

#include <QCursor>
#include <QHoverEvent>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QQuickWindow>
#include <QSGNode>

namespace Zalos::Core::Paint {

using Platform::ThemeManager;
using Platform::TooltipController;

namespace {

struct PressableNode : QSGTransformNode {
    QSGNode* back{nullptr};
    QSGNode* front{nullptr};
};

void replaceLayer(QSGNode* root, QSGNode*& layer, QSGNode* fresh, bool first) {
    if (layer) {
        root->removeChildNode(layer);
        delete layer;
    }
    layer = fresh;
    if (first) root->prependChildNode(layer);
    else root->appendChildNode(layer);
}

}

PressableItem::PressableItem(QQuickItem* parent) : DrawnItem(parent) {
    setAcceptHoverEvents(true);
    setAcceptedMouseButtons(Qt::LeftButton);
    setCursor(Qt::PointingHandCursor);
}

PressableItem::~PressableItem() {
    if (m_tooltip.isEmpty()) return;
    if (auto* tips = TooltipController::s_instance) tips->hide(this);
}

void PressableItem::syncTooltip() {
    auto* tips = TooltipController::s_instance;
    if (!tips) return;
    if (m_hovered && !m_tooltip.isEmpty()) tips->show(this, m_tooltip, m_tooltipDelay);
    else tips->hide(this);
}

void PressableItem::setTooltip(const QString& tooltip) {
    if (m_tooltip == tooltip) return;
    m_tooltip = tooltip;
    if (m_hovered) syncTooltip();
    syncAccess();
    emit tooltipChanged();
}

void PressableItem::setTooltipDelay(int delay) {
    if (m_tooltipDelay == delay) return;
    m_tooltipDelay = delay;
    emit tooltipDelayChanged();
}

void PressableItem::setInert() {
    m_inert = true;
    setAcceptHoverEvents(false);
    setAcceptedMouseButtons(Qt::NoButton);
    unsetCursor();
}

void PressableItem::setDisabledCursor(Qt::CursorShape shape) {
    m_disabledCursor = shape;
}

void PressableItem::click() {
    if (isEnabled()) activate();
}

bool PressableItem::contains(const QPointF& point) const {
    const qreal margin = touchMargin();
    return margin > 0.0 ? boundingRect().adjusted(-margin, -margin, margin, margin).contains(point) : DrawnItem::contains(point);
}

void PressableItem::repaintBack() {
    m_backDirty = true;
    update();
}

void PressableItem::updateOverlay(bool shown) {
    if (shown != m_overlayBuilt) repaintBack();
    else update();
}

void PressableItem::repaint() {
    m_frontDirty = true;
    repaintBack();
}

void PressableItem::setHovered(bool hovered, bool animated) {
    if (m_hovered == hovered) return;
    m_hovered = hovered;
    run(m_hover, hovered ? 1.0 : 0.0, animated ? m_hoverFade : 0);
    stateChanged();
    if (!m_tooltip.isEmpty()) syncTooltip();
    emit hoveredChanged();
}

void PressableItem::setPressed(bool pressed) {
    if (m_pressed == pressed) return;
    m_pressed = pressed;
    stateChanged();
    emit pressedChanged();
}

void PressableItem::hoverEnterEvent(QHoverEvent* event) {
    setHovered(true, true);
    event->ignore();
}

void PressableItem::hoverLeaveEvent(QHoverEvent* event) {
    setHovered(false, true);
    event->ignore();
}

void PressableItem::mousePressEvent(QMouseEvent*) {
    if (m_focusOnPress) forceActiveFocus(Qt::MouseFocusReason);
    setPressed(true);
    emit pressStarted();
}

void PressableItem::mouseReleaseEvent(QMouseEvent* event) {
    const bool inside = m_pressed && contains(event->position());
    setPressed(false);
    if (inside) activate();
}

void PressableItem::mouseDoubleClickEvent(QMouseEvent*) {
    setPressed(true);
}

void PressableItem::mouseUngrabEvent() {
    setPressed(false);
}

void PressableItem::keyPressEvent(QKeyEvent* event) {
    const int key = event->key();
    if (m_inert || (key != Qt::Key_Space && key != Qt::Key_Return && key != Qt::Key_Enter && key != Qt::Key_Select)) {
        DrawnItem::keyPressEvent(event);
        return;
    }
    event->accept();
    if (!event->isAutoRepeat()) activate();
}

void PressableItem::itemChange(ItemChange change, const ItemChangeData& value) {
    DrawnItem::itemChange(change, value);
    switch (change) {
    case ItemEnabledHasChanged:
        if (!m_inert) setCursor(value.boolValue ? Qt::PointingHandCursor : m_disabledCursor);
        refresh();
        [[fallthrough]];
    case ItemVisibleHasChanged:
        if (!value.boolValue) {
            setHovered(false, false);
            setPressed(false);
        }
        break;
    case ItemActiveFocusHasChanged:
        stateChanged();
        repaintBack();
        break;
    default:
        break;
    }
}

void PressableItem::paintBack(QSGNode*, qreal) const {}

void PressableItem::patchBack(QSGNode*) const {}

void PressableItem::paintFront(QSGNode*, qreal) const {}

QSGNode* PressableItem::updatePaintNode(QSGNode* oldNode, UpdatePaintNodeData*) {
    if (width() <= 0.0 || height() <= 0.0 || !window() || !ThemeManager::s_instance) {
        delete oldNode;
        m_backDirty = true;
        m_frontDirty = true;
        return nullptr;
    }
    auto* root = static_cast<PressableNode*>(oldNode);
    if (!root) {
        root = new PressableNode;
        m_backDirty = true;
        m_frontDirty = true;
    }
    const qreal dpr = ScenePaint::pixelRatio(this);
    if (m_backDirty) {
        auto* layer = new QSGTransformNode;
        paintBack(layer, dpr);
        replaceLayer(root, root->back, layer, true);
        m_backDirty = false;
    } else if (root->back) {
        patchBack(root->back);
    }
    if (m_frontDirty) {
        auto* layer = new QSGNode;
        paintFront(layer, dpr);
        replaceLayer(root, root->front, layer, false);
        m_frontDirty = false;
    }
    return root;
}

}

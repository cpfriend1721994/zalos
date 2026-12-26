#include "pressable_item.h"

#include "scene_paint.h"
#include "platform/theme_manager.h"

#include <QCursor>
#include <QHoverEvent>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QQuickWindow>
#include <QSGNode>
#include <QTimerEvent>

#include <cmath>

namespace Zalos::Core::Paint {

using Platform::ThemeManager;

namespace {

constexpr int kFrameMs = 16;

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

qreal Tween::value() const {
    if (!running()) return m_to;
    const qreal left = 1.0 - qBound(0.0, m_clock.elapsed() / qreal(m_duration), 1.0);
    return m_from + (m_to - m_from) * (1.0 - std::pow(left, qreal(int(m_curve))));
}

void Tween::go(qreal target, int duration) {
    if (qFuzzyCompare(1.0 + m_to, 1.0 + target)) return;
    m_from = value();
    m_to = target;
    m_duration = duration;
    m_clock.start();
}

void Tween::jump(qreal target) {
    m_from = target;
    m_to = target;
    m_duration = 0;
}

PressableItem::PressableItem(QQuickItem* parent) : QQuickItem(parent) {
    setFlag(ItemHasContents, true);
    setAcceptHoverEvents(true);
    setAcceptedMouseButtons(Qt::LeftButton);
    setCursor(Qt::PointingHandCursor);
    if (auto* theme = ThemeManager::s_instance) {
        connect(theme, &ThemeManager::uiScaleChanged, this, &PressableItem::refresh);
        connect(theme, &ThemeManager::systemFontFamilyChanged, this, &PressableItem::refresh);
        connect(theme, &ThemeManager::themeColorsChanged, this, &PressableItem::refresh);
    }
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
    return margin > 0.0 ? boundingRect().adjusted(-margin, -margin, margin, margin).contains(point) : QQuickItem::contains(point);
}

void PressableItem::componentComplete() {
    QQuickItem::componentComplete();
    refresh();
}

void PressableItem::refresh() {
    if (!isComponentComplete()) return;
    measure();
    repaint();
}

void PressableItem::repaintBack() {
    m_backDirty = true;
    update();
}

void PressableItem::repaint() {
    m_frontDirty = true;
    repaintBack();
}

void PressableItem::run(Tween& tween, qreal target, int duration) {
    if (duration <= 0 || !isComponentComplete() || !isVisible() || !window()) {
        tween.jump(target);
        return;
    }
    tween.go(target, duration);
    if (!m_timer.isActive()) m_timer.start(kFrameMs, this);
}

void PressableItem::timerEvent(QTimerEvent* event) {
    if (event->timerId() != m_timer.timerId()) {
        QQuickItem::timerEvent(event);
        return;
    }
    if (!animating()) m_timer.stop();
    frame();
}

void PressableItem::setHovered(bool hovered, bool animated) {
    if (m_hovered == hovered) return;
    m_hovered = hovered;
    run(m_hover, hovered ? 1.0 : 0.0, animated ? m_hoverFade : 0);
    stateChanged();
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
        QQuickItem::keyPressEvent(event);
        return;
    }
    event->accept();
    if (!event->isAutoRepeat()) activate();
}

void PressableItem::geometryChange(const QRectF& newGeometry, const QRectF& oldGeometry) {
    QQuickItem::geometryChange(newGeometry, oldGeometry);
    if (newGeometry.size() != oldGeometry.size()) refresh();
}

void PressableItem::itemChange(ItemChange change, const ItemChangeData& value) {
    QQuickItem::itemChange(change, value);
    switch (change) {
    case ItemSceneChange:
        refresh();
        break;
    case ItemDevicePixelRatioHasChanged:
        repaint();
        break;
    case ItemEnabledHasChanged:
        if (!m_inert) setCursor(value.boolValue ? Qt::PointingHandCursor : m_disabledCursor);
        repaint();
        [[fallthrough]];
    case ItemVisibleHasChanged:
        if (!value.boolValue) {
            setHovered(false, false);
            setPressed(false);
        }
        break;
    case ItemActiveFocusHasChanged:
        stateChanged();
        break;
    default:
        break;
    }
}

void PressableItem::paintBack(QSGNode*, qreal) const {}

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
        auto* layer = new QSGNode;
        paintBack(layer, dpr);
        replaceLayer(root, root->back, layer, true);
        m_backDirty = false;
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

#include "drawn_item.h"

#include "platform/theme_manager.h"

#include <QQuickWindow>
#include <QTimerEvent>

namespace Zalos::Core::Paint {

using Platform::ThemeManager;

namespace {

constexpr int kFrameMs = 16;

}

DrawnItem::DrawnItem(QQuickItem* parent) : QQuickItem(parent) {
    setFlag(ItemHasContents, true);
    if (auto* theme = ThemeManager::s_instance) connect(theme, &ThemeManager::lookChanged, this, &DrawnItem::refresh);
}

void DrawnItem::refresh() {
    if (!ready()) return;
    measure();
    repaint();
}

void DrawnItem::run(Tween& tween, qreal target, int duration) {
    if (duration <= 0 || !isComponentComplete() || !isVisible() || !window()) {
        tween.jump(target);
        return;
    }
    tween.go(target, duration);
    if (!m_frameTimer.isActive()) m_frameTimer.start(kFrameMs, this);
}

void DrawnItem::componentComplete() {
    QQuickItem::componentComplete();
    refresh();
}

void DrawnItem::timerEvent(QTimerEvent* event) {
    if (event->timerId() != m_frameTimer.timerId()) {
        QQuickItem::timerEvent(event);
        return;
    }
    if (!animating()) m_frameTimer.stop();
    frame();
}

void DrawnItem::geometryChange(const QRectF& newGeometry, const QRectF& oldGeometry) {
    QQuickItem::geometryChange(newGeometry, oldGeometry);
    if (newGeometry.size() != oldGeometry.size()) refresh();
}

void DrawnItem::itemChange(ItemChange change, const ItemChangeData& value) {
    QQuickItem::itemChange(change, value);
    if (change == ItemSceneChange) refresh();
    else if (change == ItemDevicePixelRatioHasChanged) repaint();
}

}

#include "paint/z_scroll.h"

#include "paint/scene_paint.h"
#include "platform/input_activity.h"
#include "platform/smooth_scroll.h"
#include "platform/theme_manager.h"

#include <QCursor>
#include <QHoverEvent>
#include <QMatrix4x4>
#include <QMetaMethod>
#include <QMouseEvent>
#include <QQuickWindow>
#include <QSGNode>
#include <QTimerEvent>
#include <QVariant>

#include <utility>

namespace Zalos::Core::Paint {

using Platform::InputActivity;
using Platform::SmoothScroll;
using Platform::ThemeManager;

namespace {

constexpr qreal kScrollBarMinimumRatio = 0.04;
constexpr int kScrollBarThickness = 8;
constexpr int kScrollBarTouchThickness = 14;
constexpr int kScrollBarMinimumThumb = 18;
constexpr int kScrollBarMinimumBreadth = 4;
constexpr qreal kScrollBarOpacity = 0.75;
constexpr int kScrollBarShowMs = 120;
constexpr int kScrollBarHideMs = 200;
constexpr int kScrollBarLingerMs = 450;
constexpr int kScrollBarTouchLingerMs = 900;

bool scrollBarTouch() {
    return InputActivity::s_instance && InputActivity::s_instance->touchActive();
}

struct ScrollBarNode : QSGTransformNode {
    QSGOpacityNode* fade{nullptr};
};

qreal readProp(const QObject* obj, const char* name, qreal fallback = 0.0) {
    if (!obj) return fallback;
    const QVariant v = obj->property(name);
    return v.isValid() ? v.toReal() : fallback;
}

}

ZScrollBarBase::ZScrollBarBase(QQuickItem* parent) : DrawnItem(parent) {
    setAcceptHoverEvents(true);
    setAcceptedMouseButtons(Qt::NoButton);
    syncImplicitSize();
    if (auto* input = InputActivity::s_instance) {
        connect(input, &InputActivity::touchActiveChanged, this, &ZScrollBarBase::syncImplicitSize);
    }
}

void ZScrollBarBase::setPolicy(int policy) {
    if (m_policy == policy) return;
    m_policy = policy;
    syncInput();
    syncShown();
    emit policyChanged();
}

void ZScrollBarBase::setOrientation(int orientation) {
    if (m_orientation == orientation) return;
    m_orientation = orientation;
    update();
    emit orientationChanged();
}

void ZScrollBarBase::setPosition(qreal position) {
    if (qFuzzyCompare(1.0 + m_position, 1.0 + position)) return;
    m_position = position;
    if (m_fade.value() > 0.0) update();
    emit positionChanged();
}

void ZScrollBarBase::setSize(qreal size) {
    if (qFuzzyCompare(1.0 + m_size, 1.0 + size)) return;
    m_size = size;
    syncInput();
    syncShown();
    if (m_fade.value() > 0.0) update();
    emit sizeChanged();
}

void ZScrollBarBase::setActive(bool active) {
    if (m_active == active) return;
    m_active = active;
    syncShown();
    emit activeChanged();
}

void ZScrollBarBase::setPressed(bool pressed) {
    if (m_pressed == pressed) return;
    m_pressed = pressed;
    setKeepMouseGrab(pressed);
    setKeepTouchGrab(pressed);
    syncShown();
    update();
    emit pressedChanged();
}

void ZScrollBarBase::setBarHovered(bool hovered) {
    if (m_hovered == hovered) return;
    m_hovered = hovered;
    syncShown();
}

bool ZScrollBarBase::shown() const {
    return m_policy != ZScroll::AlwaysOff && m_size < 0.999
           && (m_pressed || m_active || m_hovered || m_policy == ZScroll::AlwaysOn);
}

void ZScrollBarBase::syncImplicitSize() {
    const int side = ScenePaint::dp(scrollBarTouch() ? kScrollBarTouchThickness : kScrollBarThickness);
    setImplicitSize(side, side);
}

void ZScrollBarBase::syncInput() {
    const bool usable = m_policy != ZScroll::AlwaysOff && m_size < 0.999;
    if (usable == (acceptedMouseButtons() != Qt::NoButton)) return;
    setAcceptedMouseButtons(usable ? Qt::LeftButton : Qt::NoButton);
    if (usable) setCursor(Qt::PointingHandCursor);
    else unsetCursor();
}

void ZScrollBarBase::syncShown() {
    if (!isComponentComplete()) return;
    if (shown()) {
        m_hideTimer.stop();
        run(m_fade, kScrollBarOpacity, kScrollBarShowMs);
        update();
        return;
    }
    if (m_fade.target() <= 0.0 || m_hideTimer.isActive()) return;
    m_hideTimer.start(scrollBarTouch() ? kScrollBarTouchLingerMs : kScrollBarLingerMs, this);
}

void ZScrollBarBase::measure() {
    syncImplicitSize();
}

void ZScrollBarBase::componentComplete() {
    DrawnItem::componentComplete();
    syncInput();
    m_fade.jump(shown() ? kScrollBarOpacity : 0.0);
    update();
}

void ZScrollBarBase::timerEvent(QTimerEvent* event) {
    if (event->timerId() != m_hideTimer.timerId()) {
        DrawnItem::timerEvent(event);
        return;
    }
    m_hideTimer.stop();
    run(m_fade, 0.0, kScrollBarHideMs);
    update();
}

void ZScrollBarBase::itemChange(ItemChange change, const ItemChangeData& value) {
    DrawnItem::itemChange(change, value);
    if (change != ItemVisibleHasChanged || value.boolValue) return;
    setBarHovered(false);
    setPressed(false);
}

qreal ZScrollBarBase::along(const QPointF& point) const {
    return m_orientation == Qt::Vertical ? point.y() : point.x();
}

qreal ZScrollBarBase::trackLength() const {
    const qreal full = m_orientation == Qt::Vertical ? height() : width();
    return qMax(0.0, full - ScenePaint::dp(1) * 2);
}

qreal ZScrollBarBase::thumbLength() const {
    const qreal ratio = qMax(kScrollBarMinimumRatio, qMin(1.0, m_size));
    return qMax<qreal>(ScenePaint::dp(kScrollBarMinimumThumb), qRound(trackLength() * ratio));
}

qreal ZScrollBarBase::thumbOffset() const {
    const qreal padding = ScenePaint::dp(1);
    if (m_size >= 1.0) return padding;
    const qreal travel = qMax(0.0, trackLength() - thumbLength());
    return padding + qBound(0.0, m_position / qMax(0.001, 1.0 - m_size), 1.0) * travel;
}

QRectF ZScrollBarBase::thumbRect() const {
    const qreal padding = ScenePaint::dp(1);
    const qreal across = m_orientation == Qt::Vertical ? width() : height();
    const qreal breadth = qMax<qreal>(ScenePaint::dp(kScrollBarMinimumBreadth), across - padding * 2);
    if (m_orientation == Qt::Vertical) return {padding, thumbOffset(), breadth, thumbLength()};
    return {thumbOffset(), padding, thumbLength(), breadth};
}

void ZScrollBarBase::scrollToThumbTop(qreal thumbTop) {
    const qreal travel = qMax(0.0, trackLength() - thumbLength());
    if (!m_flickable || travel <= 0.0) return;
    const qreal fraction = qBound(0.0, (thumbTop - ScenePaint::dp(1)) / travel, 1.0);
    const bool vertical = m_orientation == Qt::Vertical;
    const qreal content = readProp(m_flickable, vertical ? "contentHeight" : "contentWidth");
    const qreal view = vertical ? m_flickable->height() : m_flickable->width();
    const qreal origin = readProp(m_flickable, vertical ? "originY" : "originX");
    m_flickable->setProperty(vertical ? "contentY" : "contentX", origin + fraction * qMax(0.0, content - view));
}

void ZScrollBarBase::hoverEnterEvent(QHoverEvent* event) {
    setBarHovered(true);
    event->ignore();
}

void ZScrollBarBase::hoverLeaveEvent(QHoverEvent* event) {
    setBarHovered(false);
    event->ignore();
}

void ZScrollBarBase::mousePressEvent(QMouseEvent* event) {
    setPressed(true);
    const qreal at = along(event->position());
    const qreal offset = thumbOffset();
    const qreal length = thumbLength();
    if (at >= offset && at <= offset + length) {
        m_pressOffset = at - offset;
        return;
    }
    m_pressOffset = length / 2.0;
    scrollToThumbTop(at - m_pressOffset);
}

void ZScrollBarBase::mouseMoveEvent(QMouseEvent* event) {
    if (m_pressed) scrollToThumbTop(along(event->position()) - m_pressOffset);
}

void ZScrollBarBase::mouseReleaseEvent(QMouseEvent*) {
    setPressed(false);
}

void ZScrollBarBase::mouseDoubleClickEvent(QMouseEvent*) {}

void ZScrollBarBase::mouseUngrabEvent() {
    setPressed(false);
}

QSGNode* ZScrollBarBase::updatePaintNode(QSGNode* oldNode, UpdatePaintNodeData*) {
    const auto* theme = ThemeManager::s_instance;
    const qreal opacity = m_fade.value();
    if (!window() || !theme || width() <= 0.0 || height() <= 0.0 || opacity <= 0.0) {
        delete oldNode;
        return nullptr;
    }
    auto* root = static_cast<ScrollBarNode*>(oldNode);
    if (!root) root = new ScrollBarNode;
    const QRectF thumb = thumbRect();
    const QColor color = m_pressed ? theme->secondaryTextColor() : theme->controlBorderColor();
    const qreal ratio = ScenePaint::pixelRatio(this);
    if (!root->fade || m_paintedColor != color || m_paintedSize != thumb.size() || m_paintedRatio != ratio) {
        delete root->fade;
        root->fade = new QSGOpacityNode;
        ScenePaint::addBox(root->fade, window(), QRectF(QPointF(0.0, 0.0), thumb.size()),
                           {.fill = color, .radius = qMin(thumb.width(), thumb.height()) / 2.0}, ratio);
        root->appendChildNode(root->fade);
        m_paintedColor = color;
        m_paintedSize = thumb.size();
        m_paintedRatio = ratio;
    }
    if (root->fade->opacity() != opacity) root->fade->setOpacity(opacity);
    QMatrix4x4 place;
    place.translate(float(thumb.x()), float(thumb.y()));
    if (root->matrix() != place) root->setMatrix(place);
    return root;
}

void ZScrollBarBase::setFlickable(QQuickItem* flickable) {
    if (m_flickable == flickable) return;
    m_flickable = flickable;
    emit flickableChanged();
}

ZScrollAttached::ZScrollAttached(QObject* parent) : QObject(parent), m_flickable(qobject_cast<QQuickItem*>(parent)) {
    if (!m_flickable) return;
    m_visibleArea = m_flickable->property("visibleArea").value<QObject*>();
    connect(m_flickable, &QQuickItem::widthChanged, this, [this]() {
        syncBar(m_vertical, true);
        syncBar(m_horizontal, false);
    });
    connect(m_flickable, &QQuickItem::heightChanged, this, [this]() {
        syncBar(m_vertical, true);
        syncBar(m_horizontal, false);
    });
    if (m_visibleArea) {
        connect(m_visibleArea, SIGNAL(yPositionChanged(qreal)), this, SLOT(syncVertical()));
        connect(m_visibleArea, SIGNAL(heightRatioChanged(qreal)), this, SLOT(syncVertical()));
        connect(m_visibleArea, SIGNAL(xPositionChanged(qreal)), this, SLOT(syncHorizontal()));
        connect(m_visibleArea, SIGNAL(widthRatioChanged(qreal)), this, SLOT(syncHorizontal()));
    }
    const QMetaObject* fmo = m_flickable->metaObject();
    if (fmo->indexOfSignal("movingChanged()") >= 0) {
        connect(m_flickable, SIGNAL(movingChanged()), this, SLOT(syncMoving()));
    }
}

ZScrollAttached::~ZScrollAttached() = default;

void ZScrollAttached::syncVertical() {
    syncBar(m_vertical, true);
}

void ZScrollAttached::syncHorizontal() {
    syncBar(m_horizontal, false);
}

void ZScrollAttached::syncMoving() {
    if (!m_flickable) return;
    const bool active = m_flickable->property("moving").toBool() || (m_smooth && m_smooth->active());
    if (m_vertical) m_vertical->setActive(active);
    if (m_horizontal) m_horizontal->setActive(active);
    if (m_scrolling == active) return;
    m_scrolling = active;
    emit scrollingChanged();
    if (!active) emit scrollEnded();
}

void ZScrollAttached::setSmooth(bool smooth) {
    if (!m_flickable || smooth == (m_smooth != nullptr)) return;
    if (smooth) {
        m_smooth = new SmoothScroll(m_flickable, this);
        connect(m_smooth, &SmoothScroll::activeChanged, this, &ZScrollAttached::syncMoving);
    } else {
        delete std::exchange(m_smooth, nullptr);
        syncMoving();
    }
    emit smoothChanged();
}

void ZScrollAttached::setVertical(ZScrollBarBase* bar) {
    if (m_vertical == bar) return;
    m_vertical = bar;
    attachBar(bar, true);
    emit verticalChanged();
}

void ZScrollAttached::setHorizontal(ZScrollBarBase* bar) {
    if (m_horizontal == bar) return;
    m_horizontal = bar;
    attachBar(bar, false);
    emit horizontalChanged();
}

void ZScrollAttached::attachBar(ZScrollBarBase* bar, bool isVertical) {
    if (!bar || !m_flickable) return;
    if (!bar->parentItem()) bar->setParentItem(m_flickable);
    bar->setZ(qMax<qreal>(bar->z(), 10.0));
    bar->setOrientation(isVertical ? Qt::Vertical : Qt::Horizontal);
    bar->setFlickable(m_flickable.data());
    syncBar(bar, isVertical);
}

void ZScrollAttached::syncBar(ZScrollBarBase* bar, bool isVertical) {
    if (!bar || !m_flickable) return;
    const qreal fw = m_flickable->width();
    const qreal fh = m_flickable->height();
    if (isVertical) {
        const qreal bw = bar->implicitWidth() > 0.0 ? bar->implicitWidth() : bar->width();
        bar->setWidth(bw);
        bar->setHeight(fh);
        bar->setX(fw - bw);
        bar->setY(0.0);
        if (m_visibleArea) {
            bar->setPosition(readProp(m_visibleArea, "yPosition", 0.0));
            bar->setSize(readProp(m_visibleArea, "heightRatio", 1.0));
        }
    } else {
        const qreal bh = bar->implicitHeight() > 0.0 ? bar->implicitHeight() : bar->height();
        bar->setHeight(bh);
        bar->setWidth(fw);
        bar->setX(0.0);
        bar->setY(fh - bh);
        if (m_visibleArea) {
            bar->setPosition(readProp(m_visibleArea, "xPosition", 0.0));
            bar->setSize(readProp(m_visibleArea, "widthRatio", 1.0));
        }
    }
}

ZScrollAttached* ZScroll::qmlAttachedProperties(QObject* object) {
    return new ZScrollAttached(object);
}

}

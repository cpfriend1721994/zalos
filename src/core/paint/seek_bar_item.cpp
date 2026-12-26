#include "seek_bar_item.h"

#include "scene_paint.h"
#include "platform/theme_manager.h"

#include <QMouseEvent>

namespace Zalos::Core::Paint {

using Platform::ThemeManager;

namespace {

constexpr int kWidth = 140;
constexpr int kHeight = 24;
constexpr int kTrack = 4;
constexpr int kKnob = 12;

}

SeekBarItem::SeekBarItem(QQuickItem* parent) : PressableItem(parent) {}

void SeekBarItem::setPosition(qreal position) {
    const qreal next = qBound(0.0, position, 1.0);
    if (m_position == next) return;
    m_position = next;
    if (!pressed()) repaintBack();
    emit positionChanged();
    if (!pressed()) emit shownPositionChanged();
}

void SeekBarItem::measure() {
    setImplicitSize(ScenePaint::dp(kWidth), ScenePaint::dp(kHeight));
}

void SeekBarItem::stateChanged() {
    if (!pressed()) setKeepMouseGrab(false);
    repaintBack();
    emit shownPositionChanged();
}

qreal SeekBarItem::positionAt(qreal x) const {
    const qreal knob = ScenePaint::dp(kKnob);
    const qreal travel = width() - knob;
    return travel > 0.0 ? qBound(0.0, (x - knob / 2.0) / travel, 1.0) : 0.0;
}

void SeekBarItem::grabAt(qreal x) {
    m_dragged = positionAt(x);
    setKeepMouseGrab(true);
}

void SeekBarItem::mousePressEvent(QMouseEvent* event) {
    grabAt(event->position().x());
    PressableItem::mousePressEvent(event);
}

void SeekBarItem::mouseDoubleClickEvent(QMouseEvent* event) {
    grabAt(event->position().x());
    PressableItem::mouseDoubleClickEvent(event);
}

void SeekBarItem::mouseMoveEvent(QMouseEvent* event) {
    if (!pressed()) return;
    m_dragged = positionAt(event->position().x());
    stateChanged();
}

void SeekBarItem::mouseReleaseEvent(QMouseEvent* event) {
    const bool dragging = pressed();
    const qreal target = positionAt(event->position().x());
    if (dragging) emit seekRequested(target);
    PressableItem::mouseReleaseEvent(event);
}

void SeekBarItem::paintBack(QSGNode* parent, qreal dpr) const {
    const auto* theme = ThemeManager::s_instance;
    const qreal track = ScenePaint::dp(kTrack);
    const qreal knob = ScenePaint::dp(kKnob);
    const qreal top = ScenePaint::centered(boundingRect(), QSizeF(0.0, track)).y();
    ScenePaint::addBox(parent, window(), QRectF(0.0, top, width(), track), {.fill = theme->dividerColor(), .radius = track / 2.0}, dpr);
    if (!isEnabled()) return;
    const qreal left = (width() - knob) * shownPosition();
    ScenePaint::addBox(parent, window(), QRectF(0.0, top, left + knob / 2.0, track), {.fill = theme->accentColor(), .radius = track / 2.0}, dpr);
    const qreal knobTop = ScenePaint::centered(boundingRect(), QSizeF(0.0, knob)).y();
    ScenePaint::addBox(parent, window(), QRectF(left, knobTop, knob, knob), {.fill = theme->accentColor(), .radius = knob / 2.0}, dpr);
}

}

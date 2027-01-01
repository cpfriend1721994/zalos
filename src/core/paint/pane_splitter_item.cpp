#include "pane_splitter_item.h"

#include "scene_paint.h"
#include "platform/theme_manager.h"
#include "platform/theme_tokens.h"

#include <QGuiApplication>
#include <QMouseEvent>
#include <QQuickWindow>
#include <QStyleHints>

#include <utility>

namespace Zalos::Core::Paint {

using Platform::ThemeManager;

namespace {

constexpr int kGripWidth = 8;
constexpr int kLineWidth = 2;
constexpr int kLeastPane = 260;
constexpr int kMostPane = 520;
constexpr int kRoomBeside = 64 + 360;
constexpr qreal kAutomaticShare = 0.34;
constexpr int kGripFadeMs = 120;

}

PaneSplitterItem::PaneSplitterItem(QQuickItem* parent) : PressableItem(parent) {
    setCursor(Qt::SplitHCursor);
    setHoverFade(kGripFadeMs);
}

qreal PaneSplitterItem::automaticWidth(qreal windowWidth) {
    return qMax<qreal>(ScenePaint::dp(kLeastPane), qMin<qreal>(ScenePaint::dp(Platform::ThemeTokens::kSidebarWidth), qRound(windowWidth * kAutomaticShare)));
}

qreal PaneSplitterItem::boundedWidth(qreal wanted, qreal windowWidth) {
    const qreal least = ScenePaint::dp(kLeastPane);
    const qreal most = qMax(least, qMin<qreal>(ScenePaint::dp(kMostPane), windowWidth - ScenePaint::dp(kRoomBeside)));
    return qRound(qBound(least, wanted, most));
}

void PaneSplitterItem::setPaneWidth(qreal width) {
    if (qFuzzyCompare(m_paneWidth, width)) return;
    m_paneWidth = width;
    emit paneWidthChanged();
}

void PaneSplitterItem::measure() {
    setImplicitWidth(ScenePaint::dp(kGripWidth));
    if (!window() || pressed()) return;
    const qreal room = window()->width();
    setPaneWidth(m_chosen > 0 ? boundedWidth(m_chosen * ScenePaint::uiScale(), room) : automaticWidth(room));
}

void PaneSplitterItem::itemChange(ItemChange change, const ItemChangeData& value) {
    if (change == ItemSceneChange) {
        disconnect(m_windowWatch);
        if (value.window) m_windowWatch = connect(value.window, &QWindow::widthChanged, this, &PaneSplitterItem::refresh);
    }
    PressableItem::itemChange(change, value);
}

void PaneSplitterItem::grab(const QMouseEvent* event) {
    setKeepMouseGrab(true);
    m_grabOffset = event->scenePosition().x() - m_paneWidth;
    m_moved = false;
}

void PaneSplitterItem::mousePressEvent(QMouseEvent* event) {
    grab(event);
    PressableItem::mousePressEvent(event);
}

void PaneSplitterItem::mouseMoveEvent(QMouseEvent* event) {
    if (!pressed() || !window()) return;
    const qreal wanted = event->scenePosition().x() - m_grabOffset;
    if (!m_moved && qAbs(wanted - m_paneWidth) < QGuiApplication::styleHints()->startDragDistance() / 2.0) return;
    m_moved = true;
    setPaneWidth(boundedWidth(wanted, window()->width()));
}

void PaneSplitterItem::mouseDoubleClickEvent(QMouseEvent* event) {
    grab(event);
    PressableItem::mouseDoubleClickEvent(event);
    emit resized(0);
}

void PaneSplitterItem::stateChanged() {
    PressableItem::stateChanged();
    if (pressed()) return;
    if (std::exchange(m_moved, false)) emit resized(qRound(m_paneWidth / ScenePaint::uiScale()));
    measure();
}

void PaneSplitterItem::paintBack(QSGNode* parent, qreal dpr) const {
    const qreal shown = pressed() ? 1.0 : hoverProgress();
    if (shown <= 0.0) return;
    const qreal line = ScenePaint::dp(kLineWidth);
    ScenePaint::addFadedBox(parent, window(), QRectF(line / 2.0, 0.0, line, height()),
                            {.fill = ThemeManager::s_instance->accentColor()}, dpr, shown);
}

}

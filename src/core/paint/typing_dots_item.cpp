#include "typing_dots_item.h"

#include "scene_paint.h"
#include "platform/theme_manager.h"

#include <QMatrix4x4>
#include <QQuickWindow>
#include <QSGNode>
#include <QTimerEvent>

#include <array>

namespace Zalos::Core::Paint {

using Platform::ThemeManager;

namespace {

constexpr int kTypingDotCount = 3;
constexpr qreal kTypingDotSide = 4.0;
constexpr qreal kTypingDotGap = 3.0;
constexpr qreal kTypingDotRise = 3.0;
constexpr int kTypingDotStepMs = 100;
constexpr int kTypingDotHalfMs = 240;
constexpr int kTypingDotDelayMs = 140;
constexpr int kTypingDotCycleMs = 2 * kTypingDotHalfMs + (kTypingDotCount - 1) * kTypingDotDelayMs;

struct TypingDotsNode : QSGTransformNode {
    std::array<QSGTransformNode*, kTypingDotCount> dots{};
};

}

TypingDotsItem::TypingDotsItem(QQuickItem* parent) : DrawnItem(parent) {
    setImplicitSize(kTypingDotCount * kTypingDotSide + (kTypingDotCount - 1) * kTypingDotGap, kTypingDotSide);
}

qreal TypingDotsItem::lift(int index, qint64 elapsedMs) {
    const qint64 phase = elapsedMs % kTypingDotCycleMs - index * kTypingDotDelayMs;
    if (phase < 0 || phase >= 2 * kTypingDotHalfMs) return 0.0;
    const qreal part = qreal(phase % kTypingDotHalfMs) / kTypingDotHalfMs;
    const qreal height = phase < kTypingDotHalfMs ? part * (2.0 - part) : 1.0 - part * part;
    return kTypingDotRise * height;
}

void TypingDotsItem::setRunning(bool running) {
    if (m_running == running) return;
    m_running = running;
    syncTimer();
    emit runningChanged();
}

void TypingDotsItem::syncTimer() {
    const bool wanted = m_running && isVisible();
    if (wanted == m_stepTimer.isActive()) return;
    if (wanted) {
        m_clock.start();
        m_stepTimer.start(kTypingDotStepMs, this);
    } else {
        m_stepTimer.stop();
    }
    update();
}

void TypingDotsItem::measure() {
    m_dotsDirty = true;
}

void TypingDotsItem::timerEvent(QTimerEvent* event) {
    if (event->timerId() != m_stepTimer.timerId()) {
        DrawnItem::timerEvent(event);
        return;
    }
    update();
}

void TypingDotsItem::itemChange(ItemChange change, const ItemChangeData& value) {
    DrawnItem::itemChange(change, value);
    if (change == ItemVisibleHasChanged) syncTimer();
}

QSGNode* TypingDotsItem::updatePaintNode(QSGNode* oldNode, UpdatePaintNodeData*) {
    const auto* theme = ThemeManager::s_instance;
    if (!window() || !theme) {
        delete oldNode;
        m_dotsDirty = true;
        return nullptr;
    }
    auto* root = static_cast<TypingDotsNode*>(oldNode);
    if (!root) {
        root = new TypingDotsNode;
        m_dotsDirty = true;
    }
    const qreal dpr = ScenePaint::pixelRatio(this);
    for (int i = 0; i < kTypingDotCount; ++i) {
        QSGTransformNode*& dot = root->dots[size_t(i)];
        if (m_dotsDirty || !dot) {
            delete dot;
            dot = new QSGTransformNode;
            ScenePaint::addBox(dot, window(), QRectF(0.0, 0.0, kTypingDotSide, kTypingDotSide),
                               {.fill = theme->accentColor(), .radius = kTypingDotSide / 2.0}, dpr);
            root->appendChildNode(dot);
        }
        QMatrix4x4 place;
        const qreal rise = m_stepTimer.isActive() ? lift(i, m_clock.elapsed()) : 0.0;
        place.translate(float(i * (kTypingDotSide + kTypingDotGap)), float(-rise));
        if (dot->matrix() != place) dot->setMatrix(place);
    }
    m_dotsDirty = false;
    return root;
}

}

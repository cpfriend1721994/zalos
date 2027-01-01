#include "platform/smooth_scroll.h"

#include "platform/theme_manager.h"

#include <QGuiApplication>
#include <QScopedValueRollback>
#include <QStyleHints>
#include <QWheelEvent>
#include <QtMath>

#include <cmath>
#include <utility>

namespace Zalos::Core::Platform {

namespace {

constexpr qreal kArrived = 0.5;

}

SmoothScroll::SmoothScroll(QQuickItem* flickable, QObject* parent) : QAbstractAnimation(parent), m_flickable(flickable) {
    if (!m_flickable) return;
    m_flickable->installEventFilter(this);
    connect(m_flickable, SIGNAL(contentYChanged()), this, SLOT(onContentMoved()));
    connect(m_flickable, &QQuickItem::visibleChanged, this, [this]() {
        if (!m_flickable->isVisible()) halt();
    });
}

qreal SmoothScroll::wheelDistance(qreal angle, int scrollLines) {
    return -angle / kNotchAngle * scrollLines * kPixelsPerLine;
}

qreal SmoothScroll::stepFor(qreal remaining, qreal elapsedMs, qreal tauMs) {
    return remaining * (1.0 - qExp(-elapsedMs / tauMs));
}

qreal SmoothScroll::joinedVelocity(qreal released, qreal caught, qreal elapsedMs) {
    const bool sameWay = (released < 0) == (caught < 0);
    const qreal joined = sameWay ? released + caught * qExp(-elapsedMs / kFlingTauMs) : released;
    return qBound(-kMaxFlingVelocity, joined, kMaxFlingVelocity);
}

qreal SmoothScroll::position() const {
    return m_flickable->property("contentY").toReal();
}

qreal SmoothScroll::minY() const {
    return m_flickable->property("originY").toReal() - m_flickable->property("topMargin").toReal();
}

qreal SmoothScroll::maxY() const {
    const qreal end = m_flickable->property("originY").toReal() + m_flickable->property("contentHeight").toReal()
        + m_flickable->property("bottomMargin").toReal() - m_flickable->height();
    return qMax(minY(), end);
}

bool SmoothScroll::moveTo(qreal y) {
    const QScopedValueRollback<bool> guard(m_moving, true);
    m_flickable->setProperty("contentY", qBound(minY(), y, maxY()));
    return y > minY() && y < maxY();
}

void SmoothScroll::onContentMoved() {
    if (!m_moving) halt();
}

void SmoothScroll::run() {
    m_hold = kHoldMs;
    if (active()) return;
    m_lastTick = 0;
    start();
}

void SmoothScroll::halt() {
    m_remaining = 0;
    m_pending = 0;
    if (active()) stop();
}

void SmoothScroll::updateState(State newState, State oldState) {
    if ((newState == Running) == (oldState == Running)) return;
    if (newState == Running) {
        m_window = m_flickable ? m_flickable->window() : nullptr;
        if (m_window) m_window->installEventFilter(this);
    } else if (m_window) {
        m_window->removeEventFilter(this);
        m_window = nullptr;
    }
    emit activeChanged();
}

void SmoothScroll::updateCurrentTime(int currentTime) {
    const int elapsed = currentTime - m_lastTick;
    if (elapsed <= 0) return;
    m_lastTick = currentTime;
    if (!m_flickable) {
        halt();
        return;
    }
    m_hold -= elapsed;
    if (m_remaining != 0 || m_pending != 0) {
        qreal step = stepFor(m_remaining, elapsed, m_tau);
        const bool arrived = qAbs(m_remaining - step) < kArrived;
        if (arrived) step = m_remaining;
        m_remaining -= step;
        const qreal target = position() + step + std::exchange(m_pending, 0.0);
        if (!moveTo(arrived ? std::round(target) : target)) m_remaining = 0;
    }
    if (m_remaining == 0 && m_hold <= 0) stop();
}

bool SmoothScroll::scrollNotch(qreal distance, bool eased) {
    const qreal here = position();
    if (distance < 0 ? here <= minY() : here >= maxY()) {
        halt();
        return false;
    }
    if (m_tau != kWheelTauMs || (m_remaining < 0) != (distance < 0)) m_remaining = 0;
    if ((m_pending < 0) != (distance < 0)) m_pending = 0;
    m_tau = kWheelTauMs;
    (eased ? m_remaining : m_pending) += distance;
    run();
    return true;
}

void SmoothScroll::trackTouchpad(QWheelEvent* event) {
    const qint64 now = qint64(event->timestamp());
    if (event->phase() == Qt::ScrollBegin) {
        m_samples.clear();
        return;
    }
    if (event->phase() == Qt::ScrollEnd) {
        fling(now);
        m_samples.clear();
        return;
    }
    if (event->phase() != Qt::ScrollUpdate || event->pixelDelta().y() == 0) return;
    while (!m_samples.isEmpty() && now - m_samples.constFirst().time > kVelocityWindowMs) m_samples.removeFirst();
    m_samples.append({now, -qreal(event->pixelDelta().y())});
}

void SmoothScroll::catchFling(qint64 caughtAt) {
    const qreal velocity = m_tau == kFlingTauMs ? m_remaining / kFlingTauMs : 0;
    halt();
    m_caught = velocity;
    m_caughtAt = caughtAt;
}

void SmoothScroll::fling(qint64 releasedAt) {
    const qreal caught = std::exchange(m_caught, 0.0);
    while (!m_samples.isEmpty() && releasedAt - m_samples.constFirst().time > kVelocityWindowMs) m_samples.removeFirst();
    if (m_samples.size() < 2 || !m_flickable->property("movingVertically").toBool()) return;
    const qint64 span = releasedAt - m_samples.constFirst().time;
    if (span <= 0) return;
    qreal travelled = 0;
    for (qsizetype i = 1; i < m_samples.size(); ++i) travelled += m_samples.at(i).delta;
    const qreal velocity = joinedVelocity(travelled / span, caught, qMax<qint64>(0, releasedAt - m_caughtAt));
    const qreal distance = velocity * kFlingTauMs;
    if (qAbs(distance) < kMinFlingDistance) return;
    m_remaining = distance;
    m_tau = kFlingTauMs;
    run();
}

bool SmoothScroll::handleWheel(QWheelEvent* event) {
    if (!m_flickable->property("interactive").toBool()) return false;
    if (event->phase() != Qt::NoScrollPhase) {
        trackTouchpad(event);
        return false;
    }
    const int angle = event->angleDelta().y();
    if (angle == 0 || qAbs(event->angleDelta().x()) > qAbs(angle)) return false;
    const qreal distance = wheelDistance(angle, QGuiApplication::styleHints()->wheelScrollLines());
    const bool eased = qAbs(angle) >= kNotchAngle && !(ThemeManager::s_instance && ThemeManager::s_instance->reducedMotion());
    if (!scrollNotch(distance, eased)) return false;
    event->accept();
    return true;
}

bool SmoothScroll::eventFilter(QObject* watched, QEvent* event) {
    if (!m_flickable) return false;
    if (watched == m_flickable) return event->type() == QEvent::Wheel && handleWheel(static_cast<QWheelEvent*>(event));
    switch (event->type()) {
    case QEvent::MouseButtonPress:
    case QEvent::TouchBegin:
        halt();
        break;
    case QEvent::Wheel:
        if (static_cast<QWheelEvent*>(event)->phase() == Qt::ScrollBegin) {
            catchFling(qint64(static_cast<QWheelEvent*>(event)->timestamp()));
        }
        break;
    default:
        break;
    }
    return false;
}

}

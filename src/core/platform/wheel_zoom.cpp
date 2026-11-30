#include "wheel_zoom.h"

#include <QVariant>
#include <QWheelEvent>
#include <cstdlib>

namespace Zalos::Core::Platform {

WheelZoom::WheelZoom(QObject* parent) : QObject(parent) {
    m_clock.start();
}

bool WheelZoom::eventFilter(QObject* watched, QEvent* event) {
    if (event->type() != QEvent::Wheel) return QObject::eventFilter(watched, event);
    auto* wheel = static_cast<QWheelEvent*>(event);
    if ((wheel->modifiers() & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier)) != Qt::ControlModifier) {
        return QObject::eventFilter(watched, event);
    }
    if (watched && watched->property("wheelZoomSuppressed").toBool()) {
        return QObject::eventFilter(watched, event);
    }
    if (wheel->phase() == Qt::ScrollBegin) {
        m_angleAccum = 0;
        m_pixelAccum = 0;
    }
    if (wheel->phase() == Qt::ScrollEnd || wheel->phase() == Qt::ScrollMomentum) {
        m_angleAccum = 0;
        m_pixelAccum = 0;
        event->accept();
        return true;
    }

    const bool discrete = (wheel->phase() == Qt::NoScrollPhase && wheel->pixelDelta().isNull());
    int step = 0;
    const int dyAngle = wheel->angleDelta().y();
    const int dyPixel = wheel->pixelDelta().y();
    if (dyAngle != 0) {
        if ((dyAngle > 0 && m_angleAccum < 0) || (dyAngle < 0 && m_angleAccum > 0)) m_angleAccum = 0;
        m_angleAccum += dyAngle;
        if (std::abs(m_angleAccum) >= kAngleThreshold) {
            step = m_angleAccum > 0 ? 1 : -1;
            m_angleAccum = 0;
            m_pixelAccum = 0;
        }
    } else if (dyPixel != 0) {
        if ((dyPixel > 0 && m_pixelAccum < 0) || (dyPixel < 0 && m_pixelAccum > 0)) m_pixelAccum = 0;
        m_pixelAccum += dyPixel;
        if (std::abs(m_pixelAccum) >= kPixelThreshold) {
            step = m_pixelAccum > 0 ? 1 : -1;
            m_angleAccum = 0;
            m_pixelAccum = 0;
        }
    }

    if (step != 0) {
        if (discrete) {
            emit zoomStep(step);
        } else {
            const qint64 now = m_clock.elapsed();
            if (!m_hasStepped || (now - m_lastStepMs) >= kCooldownMs) {
                m_hasStepped = true;
                m_lastStepMs = now;
                emit zoomStep(step);
            }
        }
    }

    event->accept();
    return true;
}

}

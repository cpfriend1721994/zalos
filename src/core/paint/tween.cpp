#include "tween.h"

#include <QEasingCurve>

#include <cmath>

namespace Zalos::Core::Paint {

qreal Tween::value() const {
    if (!running()) return m_to;
    const qreal passed = qBound(0.0, m_clock.elapsed() / qreal(m_duration), 1.0);
    static const QEasingCurve back(QEasingCurve::OutBack);
    const qreal progress = m_curve == Curve::OutBack ? back.valueForProgress(passed) : 1.0 - std::pow(1.0 - passed, qreal(int(m_curve)));
    return m_from + (m_to - m_from) * progress;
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

}

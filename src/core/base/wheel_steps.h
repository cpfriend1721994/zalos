#pragma once

#include <QElapsedTimer>
#include <Qt>

#include <cstdlib>

namespace Zalos::Core {

class WheelSteps {
public:
    static constexpr int kAngleThreshold = 120;
    static constexpr int kPixelThreshold = 40;

    explicit WheelSteps(qint64 cooldownMs) : m_cooldownMs(cooldownMs) {}

    int take(int angle, int pixel, Qt::ScrollPhase phase, bool paced) {
        if (phase == Qt::ScrollBegin || phase == Qt::ScrollEnd || phase == Qt::ScrollMomentum) reset();
        if (phase == Qt::ScrollEnd || phase == Qt::ScrollMomentum) return 0;
        const bool byAngle = angle != 0;
        const int delta = byAngle ? angle : pixel;
        int& total = byAngle ? m_angle : m_pixel;
        if ((delta > 0 && total < 0) || (delta < 0 && total > 0)) total = 0;
        total += delta;
        if (std::abs(total) < (byAngle ? kAngleThreshold : kPixelThreshold)) return 0;
        const int step = total > 0 ? 1 : -1;
        reset();
        if (!paced) return step;
        if (m_sinceStep.isValid() && m_sinceStep.elapsed() < m_cooldownMs) return 0;
        m_sinceStep.start();
        return step;
    }

private:
    void reset() {
        m_angle = 0;
        m_pixel = 0;
    }

    QElapsedTimer m_sinceStep;
    qint64 m_cooldownMs;
    int m_angle{0};
    int m_pixel{0};
};

}

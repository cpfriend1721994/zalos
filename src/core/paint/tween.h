#pragma once

#include <QElapsedTimer>

namespace Zalos::Core::Paint {

class Tween {
public:
    enum class Curve : quint8 { Linear = 1, OutQuad = 2, OutCubic = 3, OutBack = 4 };

    explicit Tween(Curve curve = Curve::Linear, qreal start = 0.0) : m_from(start), m_to(start), m_curve(curve) {}

    qreal value() const;
    qreal target() const { return m_to; }
    bool running() const { return m_duration > 0 && m_clock.elapsed() < m_duration; }
    void go(qreal target, int duration);
    void jump(qreal target);

private:
    QElapsedTimer m_clock;
    qreal m_from{0.0};
    qreal m_to{0.0};
    int m_duration{0};
    Curve m_curve{Curve::Linear};
};

}

#pragma once

#include <QElapsedTimer>
#include <QObject>

namespace Zalos::Core::Platform {

class WheelZoom : public QObject {
    Q_OBJECT
public:
    static constexpr int kAngleThreshold = 120;
    static constexpr int kPixelThreshold = 40;
    static constexpr qint64 kCooldownMs = 120;

    explicit WheelZoom(QObject* parent = nullptr);

signals:
    void zoomStep(int delta);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    QElapsedTimer m_clock;
    qint64 m_lastStepMs{0};
    bool m_hasStepped{false};
    int m_angleAccum{0};
    int m_pixelAccum{0};
};

}

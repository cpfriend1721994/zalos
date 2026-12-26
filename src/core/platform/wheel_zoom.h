#pragma once

#include "base/wheel_steps.h"

#include <QObject>

namespace Zalos::Core::Platform {

class WheelZoom : public QObject {
    Q_OBJECT
public:
    static constexpr qint64 kCooldownMs = 120;

    explicit WheelZoom(QObject* parent = nullptr);

signals:
    void zoomStep(int delta);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    WheelSteps m_steps{kCooldownMs};
};

}

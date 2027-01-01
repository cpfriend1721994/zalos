#pragma once

#include <QTimer>

#include <utility>

namespace Zalos::Core {

template <typename Owner, typename Slot>
QTimer* singleShotTimer(Owner* owner, int intervalMs, Slot&& slot) {
    auto* timer = new QTimer(owner);
    timer->setSingleShot(true);
    timer->setInterval(intervalMs);
    QObject::connect(timer, &QTimer::timeout, owner, std::forward<Slot>(slot));
    return timer;
}

}

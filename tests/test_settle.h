#pragma once

#include <concepts>

#include <QElapsedTimer>
#include <QQuickWindow>
#include <QTest>
#include <QtQuickTest/quicktest.h>
#include <QtCore/private/qabstractanimation_p.h>
#include <QtQml/private/qabstractanimationjob_p.h>

namespace TestSupport {

template <typename T>
concept HasSpeedModifier = requires(T* timer, qreal speed) {
    { timer->getSpeedModifier() } -> std::convertible_to<qreal>;
    timer->setSpeedModifier(speed);
};

template <typename Timer>
qreal swapSpeedModifier(Timer* timer, qreal speed) {
    if constexpr (HasSpeedModifier<Timer>) {
        const qreal previous = timer->getSpeedModifier();
        timer->setSpeedModifier(speed);
        return previous;
    } else {
        return 1.0;
    }
}

class FastAnimations {
public:
    explicit FastAnimations(qreal speed = 20.0)
        : m_previous(swapSpeedModifier(QUnifiedTimer::instance(true), speed)) {}
    ~FastAnimations() { swapSpeedModifier(QUnifiedTimer::instance(true), m_previous); }
    FastAnimations(const FastAnimations&) = delete;
    FastAnimations& operator=(const FastAnimations&) = delete;

private:
    qreal m_previous = 1.0;
};

inline bool animationsRunning() {
    const qsizetype all = QUnifiedTimer::instance(true)->runningAnimationCount();
    const QQmlAnimationTimer* qml = QQmlAnimationTimer::instance(false);
    const qsizetype qmlCount = qml ? qml->runningAnimationCount() : 0;
    return all > qmlCount || (qmlCount > 0 && !qml->isPaused);
}

inline bool uiBusy(const QQuickWindow* window) {
    return animationsRunning() || QQuickTest::qIsPolishScheduled(window);
}

inline bool waitForUiSettled(const QQuickWindow* window, int timeoutMs = 1000) {
    QElapsedTimer clock;
    clock.start();
    int idlePolls = 0;
    while (clock.elapsed() < timeoutMs) {
        QTest::qWait(8);
        idlePolls = uiBusy(window) ? 0 : idlePolls + 1;
        if (idlePolls >= 2) return true;
    }
    return false;
}

}

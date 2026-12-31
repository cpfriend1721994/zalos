#pragma once

#include <QAbstractAnimation>
#include <QList>
#include <QPointer>
#include <QQuickItem>
#include <QQuickWindow>

class QWheelEvent;

namespace Zalos::Core::Platform {

class SmoothScroll : public QAbstractAnimation {
    Q_OBJECT
public:
    static constexpr qreal kNotchAngle = 120.0;
    static constexpr qreal kPixelsPerLine = 24.0;
    static constexpr qreal kWheelTauMs = 30.0;
    static constexpr qreal kFlingTauMs = 300.0;
    static constexpr int kHoldMs = 120;
    static constexpr qint64 kVelocityWindowMs = 100;
    static constexpr qreal kMaxFlingVelocity = 8.0;
    static constexpr qreal kMinFlingDistance = 12.0;

    explicit SmoothScroll(QQuickItem* flickable, QObject* parent = nullptr);

    bool active() const { return state() == Running; }
    int duration() const override { return -1; }

    static qreal wheelDistance(qreal angle, int scrollLines);
    static qreal stepFor(qreal remaining, qreal elapsedMs, qreal tauMs);
    static qreal joinedVelocity(qreal released, qreal caught, qreal elapsedMs);

signals:
    void activeChanged();

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
    void updateCurrentTime(int currentTime) override;
    void updateState(State newState, State oldState) override;

private slots:
    void onContentMoved();

private:
    struct Sample {
        qint64 time;
        qreal delta;
    };

    bool handleWheel(QWheelEvent* event);
    bool scrollNotch(qreal distance, bool eased);
    void trackTouchpad(QWheelEvent* event);
    void catchFling(qint64 caughtAt);
    void fling(qint64 releasedAt);
    void run();
    void halt();
    bool moveTo(qreal y);
    qreal position() const;
    qreal minY() const;
    qreal maxY() const;

    QPointer<QQuickItem> m_flickable;
    QPointer<QQuickWindow> m_window;
    QList<Sample> m_samples;
    qreal m_remaining{0};
    qreal m_pending{0};
    qreal m_tau{kWheelTauMs};
    qreal m_caught{0};
    qint64 m_caughtAt{0};
    int m_lastTick{0};
    int m_hold{0};
    bool m_moving{false};
};

}

#pragma once

#include <QColor>
#include <QImage>
#include <QPointF>
#include <QQuickWindow>
#include <QRectF>

#include "core/paint/avatar_item.h"

namespace TestSupport {

inline bool sameColor(const QColor& a, const QColor& b, int slack = 1) {
    return qAbs(a.red() - b.red()) <= slack && qAbs(a.green() - b.green()) <= slack && qAbs(a.blue() - b.blue()) <= slack;
}

inline int pixelSlack(const QQuickWindow* window) {
    const qreal dpr = window->effectiveDevicePixelRatio();
    return qFuzzyCompare(dpr, qreal(qRound(dpr))) ? 1 : 12;
}

inline QString lookProblem(const QImage& seen, const QImage& wanted, int slack) {
    if (seen.size() != wanted.size()) return QStringLiteral("size changed");
    int worst = 0;
    for (int y = 0; y < seen.height(); ++y) {
        for (int x = 0; x < seen.width(); ++x) {
            const QColor a = seen.pixelColor(x, y);
            const QColor b = wanted.pixelColor(x, y);
            worst = qMax(worst, qMax(qAbs(a.red() - b.red()), qMax(qAbs(a.green() - b.green()), qAbs(a.blue() - b.blue()))));
        }
    }
    return worst <= slack ? QString() : QStringLiteral("pixels differ by %1").arg(worst);
}

inline QRect avatarPixels(const Zalos::Core::Paint::AvatarItem* avatar) {
    const qreal dpr = avatar->window()->effectiveDevicePixelRatio();
    const QRectF area = avatar->mapRectToScene(avatar->boundingRect().adjusted(-4.0, -4.0, 6.0, 6.0));
    return QRectF(area.topLeft() * dpr, area.size() * dpr).toAlignedRect();
}

inline QString ringProblem(const QImage& shot, const Zalos::Core::Paint::AvatarItem* avatar, const QColor& behind) {
    const qreal dpr = avatar->window()->effectiveDevicePixelRatio();
    const QRectF dot = avatar->badgeBox();
    const QPointF center = avatar->mapToScene(dot.center()) * dpr;
    const int reach = int(dot.width() * dpr / 2.0);
    if (dot.isEmpty()) return QStringLiteral("no dot");
    for (const QPoint step : {QPoint(-1, 0), QPoint(0, -1)}) {
        bool open = false;
        QString seen;
        for (int i = reach / 2; i <= reach; ++i) {
            const QColor at = shot.pixelColor(QPointF(center).toPoint() + step * i);
            seen += at.name() + QLatin1Char(' ');
            open = open || sameColor(at, behind, pixelSlack(avatar->window()));
        }
        if (!open) return QStringLiteral("behind %1, ring %2").arg(behind.name(), seen);
    }
    return {};
}

}

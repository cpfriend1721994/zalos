#include "popup_placement.h"

#include <QPointF>
#include <algorithm>

namespace Zalos::Core::Platform {

namespace {
constexpr double kEdge = 8.0;

qreal clampCoord(qreal value, qreal size, qreal containerSize) {
    const qreal maxVal = std::max(kEdge, containerSize - size - kEdge);
    return std::clamp(value, kEdge, maxVal);
}
}

PopupPlacement::PopupPlacement(QObject* parent) : QObject(parent) {
    s_instance = this;
}

PopupPlacement::~PopupPlacement() {
    if (s_instance == this) s_instance = nullptr;
}

double PopupPlacement::mapX(QQuickItem* from, QQuickItem* to, double x, double y) const {
    if (from == nullptr) return x;
    return from->mapToItem(to, QPointF(x, y)).x();
}

double PopupPlacement::mapY(QQuickItem* from, QQuickItem* to, double x, double y) const {
    if (from == nullptr) return y;
    return from->mapToItem(to, QPointF(x, y)).y();
}

double PopupPlacement::dropdownLeft(double anchorX, double anchorWidth, double menuWidth, double rootWidth, double gap) const {
    return std::max(kEdge, std::min(anchorX + anchorWidth - menuWidth, rootWidth - menuWidth - gap));
}

double PopupPlacement::dropdownTop(double anchorY, double anchorHeight, double menuHeight, double rootHeight, double gap) const {
    double top = anchorY + anchorHeight + gap;
    if (top + menuHeight > rootHeight - kEdge) top = anchorY - menuHeight - gap;
    return std::max(kEdge, std::min(top, rootHeight - menuHeight - kEdge));
}

double PopupPlacement::contextLeft(double x, double menuWidth, double rootWidth) const {
    return std::max(kEdge, std::min(x, rootWidth - menuWidth - kEdge));
}

double PopupPlacement::contextTop(double y, double menuHeight, double rootHeight) const {
    return std::max(kEdge, y + menuHeight > rootHeight - kEdge ? y - menuHeight : y);
}

QPointF PopupPlacement::mapToOverlay(QQuickItem* item, QQuickItem* overlay, qreal localX, qreal localY) const {
    if (item == nullptr) return QPointF(localX, localY);
    return item->mapToItem(overlay, QPointF(localX, localY));
}

QPointF PopupPlacement::placeAtItem(QQuickItem* anchor, QQuickItem* overlay, qreal popupWidth, qreal popupHeight, qreal xOffset, qreal yOffset, bool preferAbove) const {
    if (anchor == nullptr || overlay == nullptr) return QPointF(xOffset, yOffset);
    const QPointF p = anchor->mapToItem(overlay, QPointF(xOffset, yOffset));
    const qreal x = clampCoord(p.x(), popupWidth, overlay->width());
    qreal rawY = preferAbove ? (p.y() - popupHeight) : p.y();
    if (preferAbove && rawY < kEdge && p.y() + popupHeight <= overlay->height() - kEdge) {
        rawY = p.y();
    } else if (!preferAbove && rawY + popupHeight > overlay->height() - kEdge) {
        rawY = p.y() - popupHeight;
    }
    const qreal y = clampCoord(rawY, popupHeight, overlay->height());
    return QPointF(x, y);
}

QPointF PopupPlacement::placeDropdown(QQuickItem* anchor, QQuickItem* overlay, qreal popupWidth, qreal popupHeight, bool alignRight, qreal gap) const {
    if (anchor == nullptr || overlay == nullptr) return QPointF(kEdge, kEdge);
    const QPointF origin = anchor->mapToItem(overlay, QPointF(0, 0));
    const qreal rawX = alignRight ? (origin.x() + anchor->width() - popupWidth) : origin.x();
    const qreal x = clampCoord(rawX, popupWidth, overlay->width());
    qreal rawY = origin.y() + anchor->height() + gap;
    if (rawY + popupHeight > overlay->height() - kEdge) rawY = origin.y() - popupHeight - gap;
    const qreal y = clampCoord(rawY, popupHeight, overlay->height());
    return QPointF(x, y);
}

QPointF PopupPlacement::placeSubMenu(QQuickItem* parentMenu, QQuickItem* triggerItem, QQuickItem* overlay, qreal subWidth, qreal subHeight, qreal overlap) const {
    if (parentMenu == nullptr || triggerItem == nullptr || overlay == nullptr) return QPointF(kEdge, kEdge);
    const QPointF menuOrigin = parentMenu->mapToItem(overlay, QPointF(0, 0));
    const qreal parentX = menuOrigin.x();
    const qreal parentW = parentMenu->width();
    const QPointF triggerOrigin = triggerItem->mapToItem(overlay, QPointF(0, 0));
    const qreal overlayW = overlay->width();
    const qreal overlayH = overlay->height();
    const qreal rightX = parentX + parentW - overlap;
    const qreal leftX = parentX - subWidth + overlap;
    qreal x = rightX;
    if (rightX + subWidth <= overlayW - kEdge) x = rightX;
    else if (leftX >= kEdge) x = leftX;
    else x = clampCoord(rightX, subWidth, overlayW);
    const qreal y = clampCoord(triggerOrigin.y(), subHeight, overlayH);
    return QPointF(x, y);
}

}

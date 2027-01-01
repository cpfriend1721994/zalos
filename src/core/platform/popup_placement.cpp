#include "popup_placement.h"

#include <QPointF>
#include <algorithm>
#include <cmath>

#include <QQuickWindow>

namespace Zalos::Core::Platform {

namespace {
constexpr double kEdge = 8.0;

qreal clampCoord(qreal value, qreal size, qreal containerSize) {
    const qreal maxVal = std::max(kEdge, containerSize - size - kEdge);
    return std::clamp(value, kEdge, maxVal);
}

qreal propertyReal(const QObject* object, const char* name) {
    return object->property(name).toReal();
}

QPointF placeAtItemPoint(QQuickItem* anchor, QQuickItem* overlay, qreal popupWidth, qreal popupHeight, qreal xOffset, qreal yOffset, bool preferAbove) {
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

QPointF placeDropdownPoint(QQuickItem* anchor, QQuickItem* overlay, qreal popupWidth, qreal popupHeight, bool alignRight, qreal gap) {
    if (anchor == nullptr || overlay == nullptr) return QPointF(kEdge, kEdge);
    const QPointF origin = anchor->mapToItem(overlay, QPointF(0, 0));
    const qreal rawX = alignRight ? (origin.x() + anchor->width() - popupWidth) : origin.x();
    const qreal x = clampCoord(rawX, popupWidth, overlay->width());
    qreal rawY = origin.y() + anchor->height() + gap;
    if (rawY + popupHeight > overlay->height() - kEdge) rawY = origin.y() - popupHeight - gap;
    const qreal y = clampCoord(rawY, popupHeight, overlay->height());
    return QPointF(x, y);
}

QPointF placeSubMenuPoint(QQuickItem* parentMenu, QQuickItem* triggerItem, QQuickItem* overlay, qreal subWidth, qreal subHeight, qreal overlap) {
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

void PopupPlacement::mapItemToOverlay(QQuickItem* item, QQuickItem* overlay, qreal localX, qreal localY) {
    const QPointF p = mapToOverlay(item, overlay, localX, localY);
    m_mappedX = p.x();
    m_mappedY = p.y();
    emit mappedChanged();
}

QPointF PopupPlacement::pointInArea(const QPointF& at, const QSizeF& popup, const QSizeF& area) {
    const qreal x = at.x() + popup.width() > area.width() - kEdge ? at.x() - popup.width() : at.x();
    const qreal y = at.y() + popup.height() > area.height() - kEdge ? at.y() - popup.height() : at.y();
    return {clampCoord(x, popup.width(), area.width()), clampCoord(y, popup.height(), area.height())};
}

void PopupPlacement::placeAtPoint(QQuickItem* popup, QQuickItem* area, qreal x, qreal y) const {
    if (popup == nullptr || area == nullptr) return;
    popup->setPosition(pointInArea({x, y}, {popup->width(), std::max(popup->height(), popup->implicitHeight())}, area->size()));
}

void PopupPlacement::placeMenuAtItem(QObject* menu, QQuickItem* anchor, QQuickItem* overlay, qreal xOffset, qreal yOffset) const {
    if (menu == nullptr) return;
    const QPointF p = placeAtItemPoint(anchor, overlay, propertyReal(menu, "width"), propertyReal(menu, "height"), xOffset, yOffset, false);
    menu->setProperty("x", p.x());
    menu->setProperty("y", p.y());
}

void PopupPlacement::placeDropdownMenu(QObject* menu, QQuickItem* anchor, QQuickItem* overlay, bool alignRight, qreal gap) const {
    if (menu == nullptr) return;
    const qreal w = propertyReal(menu, "width");
    const qreal h = std::max(propertyReal(menu, "height"), propertyReal(menu, "implicitHeight"));
    const QPointF pos = placeDropdownPoint(anchor, overlay, w, h, alignRight, gap);
    const QPointF origin = mapToOverlay(anchor, overlay, 0, 0);
    menu->setProperty("x", pos.x() - origin.x());
    menu->setProperty("y", pos.y() - origin.y());
}

void PopupPlacement::placeSubMenuAt(QObject* subMenu, QQuickItem* parentMenu, QQuickItem* triggerItem, QQuickItem* overlay, qreal overlap) const {
    if (subMenu == nullptr) return;
    const qreal subW = std::max(propertyReal(subMenu, "width"), propertyReal(subMenu, "implicitWidth"));
    const qreal subH = std::max(propertyReal(subMenu, "height"), propertyReal(subMenu, "implicitHeight"));
    const QPointF pos = placeSubMenuPoint(parentMenu, triggerItem, overlay, subW, subH, overlap);
    subMenu->setProperty("x", pos.x());
    subMenu->setProperty("y", pos.y());
}

void PopupPlacement::placeUnderCorner(QQuickItem* menu, QQuickItem* anchor, QQuickItem* overlay, double gap) const {
    if (menu == nullptr || anchor == nullptr) return;
    const QPointF corner = anchor->mapToItem(overlay, QPointF(anchor->width(), anchor->height()));
    menu->setX(corner.x() - menu->width());
    menu->setY(corner.y() + gap);
}

double PopupPlacement::aboveLeft(QQuickItem* anchor, QQuickItem* area, double menuWidth, double limitWidth, double gap) const {
    const double px = mapX(anchor, area, 0, 0);
    const double x = px + menuWidth > limitWidth - gap ? px - menuWidth : px;
    return std::max(kEdge, std::min(x, limitWidth - menuWidth - gap));
}

double PopupPlacement::aboveTop(QQuickItem* anchor, QQuickItem* area, double menuHeight, double gap) const {
    const double areaHeight = area != nullptr ? area->height() : 0.0;
    return std::max(kEdge, std::min(mapY(anchor, area, 0, 0) - menuHeight - gap, areaHeight - menuHeight - kEdge));
}

void PopupPlacement::snapPopupBackground(QObject* popup) const {
    if (popup == nullptr) return;
    thread_local bool s_snapping = false;
    if (s_snapping) return;
    struct Guard {
        bool& flag;
        ~Guard() { flag = false; }
    };
    s_snapping = true;
    Guard guard{s_snapping};
    auto* content = popup->property("contentItem").value<QQuickItem*>();
    QQuickItem* frame = content != nullptr ? content->parentItem() : nullptr;
    if (frame == nullptr || frame->window() == nullptr || frame->width() <= 0 || frame->height() <= 0) return;
    const qreal dpr = std::max<qreal>(1.0, frame->window()->effectiveDevicePixelRatio());
    const auto snap = [dpr](qreal v) { return std::round(v * dpr) / dpr; };
    const QPointF topLeft = frame->mapToScene(QPointF(0, 0));
    const QPointF bottomRight = frame->mapToScene(QPointF(frame->width(), frame->height()));
    const auto apply = [popup](const char* name, qreal value) {
        if (std::abs(popup->property(name).toReal() - value) > 0.001) popup->setProperty(name, value);
    };
    apply("leftInset", snap(topLeft.x()) - topLeft.x());
    apply("topInset", snap(topLeft.y()) - topLeft.y());
    apply("rightInset", bottomRight.x() - snap(bottomRight.x()));
    apply("bottomInset", bottomRight.y() - snap(bottomRight.y()));
    const auto shiftPadding = [popup, &apply](const char* side, const char* baseKey, const char* appliedKey, qreal delta) {
        const qreal current = popup->property(side).toReal();
        const QVariant applied = popup->property(appliedKey);
        const qreal base = applied.isValid() && std::abs(applied.toReal() - current) < 0.001
            ? popup->property(baseKey).toReal() : current;
        popup->setProperty(baseKey, base);
        apply(side, base + delta);
        popup->setProperty(appliedKey, base + delta);
    };
    const qreal dx = snap(topLeft.x()) - topLeft.x();
    const qreal dy = snap(topLeft.y()) - topLeft.y();
    shiftPadding("leftPadding", "_zSnapBaseLeft", "_zSnapAppliedLeft", dx);
    shiftPadding("rightPadding", "_zSnapBaseRight", "_zSnapAppliedRight", -dx);
    shiftPadding("topPadding", "_zSnapBaseTop", "_zSnapAppliedTop", dy);
    shiftPadding("bottomPadding", "_zSnapBaseBottom", "_zSnapAppliedBottom", -dy);
}

}

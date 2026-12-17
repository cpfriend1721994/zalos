#pragma once

#include <QObject>
#include <QPointF>
#include <QQuickItem>

namespace Zalos::Core::Platform {

class PopupPlacement : public QObject {
    Q_OBJECT

public:
    explicit PopupPlacement(QObject* parent = nullptr);
    ~PopupPlacement() override;
    static inline PopupPlacement* s_instance = nullptr;

    Q_INVOKABLE double mapX(QQuickItem* from, QQuickItem* to, double x, double y) const;
    Q_INVOKABLE double mapY(QQuickItem* from, QQuickItem* to, double x, double y) const;
    Q_INVOKABLE double dropdownLeft(double anchorX, double anchorWidth, double menuWidth, double rootWidth, double gap) const;
    Q_INVOKABLE double dropdownTop(double anchorY, double anchorHeight, double menuHeight, double rootHeight, double gap) const;
    Q_INVOKABLE double contextLeft(double x, double menuWidth, double rootWidth) const;
    Q_INVOKABLE double contextTop(double y, double menuHeight, double rootHeight) const;
    Q_INVOKABLE QPointF mapToOverlay(QQuickItem* item, QQuickItem* overlay, qreal localX = 0, qreal localY = 0) const;
    Q_INVOKABLE QPointF placeAtItem(QQuickItem* anchor, QQuickItem* overlay, qreal popupWidth, qreal popupHeight, qreal xOffset = 0, qreal yOffset = 0, bool preferAbove = false) const;
    Q_INVOKABLE QPointF placeDropdown(QQuickItem* anchor, QQuickItem* overlay, qreal popupWidth, qreal popupHeight, bool alignRight = false, qreal gap = 4) const;
    Q_INVOKABLE QPointF placeSubMenu(QQuickItem* parentMenu, QQuickItem* triggerItem, QQuickItem* overlay, qreal subWidth, qreal subHeight, qreal overlap = 2) const;
};

}

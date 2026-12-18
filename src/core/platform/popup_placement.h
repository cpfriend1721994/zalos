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
    Q_INVOKABLE void placeMenuAtItem(QObject* menu, QQuickItem* anchor, QQuickItem* overlay, qreal xOffset, qreal yOffset) const;
    Q_INVOKABLE void placeDropdownMenu(QObject* menu, QQuickItem* anchor, QQuickItem* overlay, bool alignRight, qreal gap) const;
    Q_INVOKABLE void placeSubMenuAt(QObject* subMenu, QQuickItem* parentMenu, QQuickItem* triggerItem, QQuickItem* overlay, qreal overlap) const;
};

}

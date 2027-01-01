#pragma once

#include <QObject>
#include <QPointF>
#include <QQuickItem>

namespace Zalos::Core::Platform {

class PopupPlacement : public QObject {
    Q_OBJECT
    Q_PROPERTY(qreal mappedX READ mappedX NOTIFY mappedChanged FINAL)
    Q_PROPERTY(qreal mappedY READ mappedY NOTIFY mappedChanged FINAL)

public:
    explicit PopupPlacement(QObject* parent = nullptr);
    ~PopupPlacement() override;
    static inline PopupPlacement* s_instance = nullptr;

    Q_INVOKABLE double mapX(QQuickItem* from, QQuickItem* to, double x, double y) const;
    Q_INVOKABLE double mapY(QQuickItem* from, QQuickItem* to, double x, double y) const;
    Q_INVOKABLE double contextLeft(double x, double menuWidth, double rootWidth) const;
    Q_INVOKABLE double contextTop(double y, double menuHeight, double rootHeight) const;
    QPointF mapToOverlay(QQuickItem* item, QQuickItem* overlay, qreal localX = 0, qreal localY = 0) const;
    Q_INVOKABLE void mapItemToOverlay(QQuickItem* item, QQuickItem* overlay, qreal localX = 0, qreal localY = 0);
    qreal mappedX() const { return m_mappedX; }
    qreal mappedY() const { return m_mappedY; }
    static QPointF pointInArea(const QPointF& at, const QSizeF& popup, const QSizeF& area);
    Q_INVOKABLE void placeAtPoint(QQuickItem* popup, QQuickItem* area, qreal x, qreal y) const;
    Q_INVOKABLE void placeMenuAtItem(QObject* menu, QQuickItem* anchor, QQuickItem* overlay, qreal xOffset, qreal yOffset) const;
    Q_INVOKABLE void placeDropdownMenu(QObject* menu, QQuickItem* anchor, QQuickItem* overlay, bool alignRight, qreal gap) const;
    Q_INVOKABLE void placeSubMenuAt(QObject* subMenu, QQuickItem* parentMenu, QQuickItem* triggerItem, QQuickItem* overlay, qreal overlap) const;
    Q_INVOKABLE void placeUnderCorner(QQuickItem* menu, QQuickItem* anchor, QQuickItem* overlay, double gap) const;
    Q_INVOKABLE double aboveLeft(QQuickItem* anchor, QQuickItem* area, double menuWidth, double limitWidth, double gap) const;
    Q_INVOKABLE double aboveTop(QQuickItem* anchor, QQuickItem* area, double menuHeight, double gap) const;
    Q_INVOKABLE void snapPopupBackground(QObject* popup) const;

signals:
    void mappedChanged();

private:
    qreal m_mappedX{0.0};
    qreal m_mappedY{0.0};
};

}

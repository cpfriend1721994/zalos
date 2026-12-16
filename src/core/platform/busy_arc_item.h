#pragma once

#include <QColor>
#include <QQuickItem>
#include <QSizeF>
#include <QtQml/qqmlregistration.h>

namespace Zalos::Core::Platform {

class BusyArcItem : public QQuickItem {
    Q_OBJECT
    QML_NAMED_ELEMENT(BusyArcItem)
    Q_PROPERTY(QColor color READ color WRITE setColor NOTIFY colorChanged FINAL)
    Q_PROPERTY(qreal strokeWidth READ strokeWidth WRITE setStrokeWidth NOTIFY strokeWidthChanged FINAL)

public:
    explicit BusyArcItem(QQuickItem* parent = nullptr);
    ~BusyArcItem() override = default;

    QColor color() const { return m_color; }
    void setColor(const QColor& color);

    qreal strokeWidth() const { return m_strokeWidth; }
    void setStrokeWidth(qreal strokeWidth);

signals:
    void colorChanged();
    void strokeWidthChanged();

protected:
    QSGNode* updatePaintNode(QSGNode* oldNode, UpdatePaintNodeData* data) override;
    void geometryChange(const QRectF& newGeometry, const QRectF& oldGeometry) override;
    void itemChange(ItemChange change, const ItemChangeData& value) override;

private:
    QColor m_color{QColor(0x00, 0x68, 0xFF)};
    qreal m_strokeWidth{2.0};
    QSizeF m_renderedSize;
    qreal m_renderedDpr{0.0};
    bool m_dirty{true};
};

}

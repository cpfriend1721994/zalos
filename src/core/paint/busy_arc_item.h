#pragma once

#include "drawn_item.h"

#include <QColor>
#include <QSizeF>

namespace Zalos::Core::Paint {

class BusyArcItem : public DrawnItem {
    Q_OBJECT
    QML_NAMED_ELEMENT(BusyArcItem)
    Q_PROPERTY(QColor color READ color WRITE setColor NOTIFY colorChanged FINAL)
    Q_PROPERTY(qreal strokeWidth READ strokeWidth WRITE setStrokeWidth NOTIFY strokeWidthChanged FINAL)

public:
    explicit BusyArcItem(QQuickItem* parent = nullptr);
    ~BusyArcItem() override = default;

    QColor color() const { return m_color; }
    void setColor(const QColor& color) { assign(m_color, color, &BusyArcItem::colorChanged); }

    qreal strokeWidth() const { return m_strokeWidth; }
    void setStrokeWidth(qreal strokeWidth) { assign(m_strokeWidth, strokeWidth, &BusyArcItem::strokeWidthChanged); }

signals:
    void colorChanged();
    void strokeWidthChanged();

protected:
    void repaint() override;
    QSGNode* updatePaintNode(QSGNode* oldNode, UpdatePaintNodeData* data) override;

private:
    QColor m_color{QColor(0x00, 0x68, 0xFF)};
    qreal m_strokeWidth{2.0};
    QSizeF m_renderedSize;
    qreal m_renderedDpr{0.0};
    bool m_dirty{true};
};

}

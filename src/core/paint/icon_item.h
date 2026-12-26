#pragma once

#include "drawn_item.h"

#include <QColor>

namespace Zalos::Core::Paint {

class IconItem : public DrawnItem {
    Q_OBJECT
    QML_NAMED_ELEMENT(ZIcon)
    Q_PROPERTY(QString name READ name WRITE setName NOTIFY nameChanged FINAL)
    Q_PROPERTY(QColor color READ color WRITE setColor NOTIFY colorChanged FINAL)
    Q_PROPERTY(qreal size READ iconSize WRITE setIconSize NOTIFY iconSizeChanged FINAL)
    Q_PROPERTY(int scaledSize READ scaledSize NOTIFY scaledSizeChanged FINAL)

public:
    explicit IconItem(QQuickItem* parent = nullptr);
    ~IconItem() override = default;

    QString name() const { return m_name; }
    void setName(const QString& name) { assign(m_name, name, &IconItem::nameChanged); }
    QColor color() const { return m_color; }
    void setColor(const QColor& color) { assign(m_color, color, &IconItem::colorChanged); }
    qreal iconSize() const { return m_size; }
    void setIconSize(qreal size) { assign(m_size, size, &IconItem::iconSizeChanged); }
    int scaledSize() const { return m_scaledSize; }

signals:
    void nameChanged();
    void colorChanged();
    void iconSizeChanged();
    void scaledSizeChanged();

protected:
    bool ready() const override { return true; }
    void measure() final;
    QSGNode* updatePaintNode(QSGNode* oldNode, UpdatePaintNodeData* data) override;

private:
    QString m_name;
    QColor m_color{Qt::white};
    qreal m_size{20.0};
    int m_scaledSize{0};
};

}

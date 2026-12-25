#pragma once

#include <QColor>
#include <QQuickItem>
#include <QtQml/qqmlregistration.h>

namespace Zalos::Core::Platform {

class IconItem : public QQuickItem {
    Q_OBJECT
    QML_NAMED_ELEMENT(ZIcon)
    Q_PROPERTY(QString name READ name WRITE setName NOTIFY nameChanged FINAL)
    Q_PROPERTY(QColor color READ color WRITE setColor NOTIFY colorChanged FINAL)
    Q_PROPERTY(qreal size READ iconSize WRITE setIconSize NOTIFY iconSizeChanged FINAL)
    Q_PROPERTY(bool filled READ filled WRITE setFilled NOTIFY filledChanged FINAL)
    Q_PROPERTY(bool scaleWithUi READ scaleWithUi WRITE setScaleWithUi NOTIFY scaleWithUiChanged FINAL)
    Q_PROPERTY(int scaledSize READ scaledSize NOTIFY scaledSizeChanged FINAL)

public:
    explicit IconItem(QQuickItem* parent = nullptr);
    ~IconItem() override = default;

    QString name() const { return m_name; }
    void setName(const QString& name);
    QColor color() const { return m_color; }
    void setColor(const QColor& color);
    qreal iconSize() const { return m_size; }
    void setIconSize(qreal size);
    bool filled() const { return m_filled; }
    void setFilled(bool filled);
    bool scaleWithUi() const { return m_scaleWithUi; }
    void setScaleWithUi(bool scaleWithUi);
    int scaledSize() const { return m_scaledSize; }

signals:
    void nameChanged();
    void colorChanged();
    void iconSizeChanged();
    void filledChanged();
    void scaleWithUiChanged();
    void scaledSizeChanged();

protected:
    QSGNode* updatePaintNode(QSGNode* oldNode, UpdatePaintNodeData* data) override;
    void geometryChange(const QRectF& newGeometry, const QRectF& oldGeometry) override;
    void itemChange(ItemChange change, const ItemChangeData& value) override;

private:
    void applyScaledSize();

    QString m_name;
    QColor m_color{Qt::white};
    qreal m_size{20.0};
    int m_scaledSize{0};
    bool m_filled{true};
    bool m_scaleWithUi{true};
};

}

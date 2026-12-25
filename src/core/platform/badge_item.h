#pragma once

#include <QColor>
#include <QFont>
#include <QQuickItem>
#include <QtQml/qqmlregistration.h>

namespace Zalos::Core::Platform {

class BadgeItem : public QQuickItem {
    Q_OBJECT
    QML_NAMED_ELEMENT(BadgeItem)
    Q_PROPERTY(int count READ count WRITE setCount NOTIFY countChanged FINAL)
    Q_PROPERTY(qreal size READ badgeSize WRITE setBadgeSize NOTIFY badgeSizeChanged FINAL)
    Q_PROPERTY(qreal sidePadding READ sidePadding WRITE setSidePadding NOTIFY sidePaddingChanged FINAL)
    Q_PROPERTY(int fontPixelSize READ fontPixelSize WRITE setFontPixelSize RESET resetFontPixelSize NOTIFY fontChanged FINAL)
    Q_PROPERTY(int fontWeight READ fontWeight WRITE setFontWeight NOTIFY fontChanged FINAL)
    Q_PROPERTY(QColor borderColor READ borderColor WRITE setBorderColor NOTIFY borderChanged FINAL)
    Q_PROPERTY(qreal borderWidth READ borderWidth WRITE setBorderWidth NOTIFY borderChanged FINAL)

public:
    explicit BadgeItem(QQuickItem* parent = nullptr);
    ~BadgeItem() override = default;

    int count() const { return m_count; }
    void setCount(int count);
    qreal badgeSize() const { return m_size; }
    void setBadgeSize(qreal size);
    qreal sidePadding() const { return m_sidePadding; }
    void setSidePadding(qreal padding);
    int fontPixelSize() const;
    void setFontPixelSize(int pixels);
    void resetFontPixelSize() { setFontPixelSize(0); }
    int fontWeight() const { return m_fontWeight; }
    void setFontWeight(int weight);
    QColor borderColor() const { return m_borderColor; }
    void setBorderColor(const QColor& color);
    qreal borderWidth() const { return m_borderWidth; }
    void setBorderWidth(qreal width);

    static QString label(int count);
    static QSizeF sizeFor(int count, qreal size, qreal sidePadding, const QFont& font);
    static void paint(QSGNode* parent, QQuickWindow* window, const QRectF& rect, int count, const QFont& font, qreal dpr,
                      const QColor& border = Qt::transparent, qreal borderWidth = 0.0);

signals:
    void countChanged();
    void badgeSizeChanged();
    void sidePaddingChanged();
    void fontChanged();
    void borderChanged();

protected:
    QSGNode* updatePaintNode(QSGNode* oldNode, UpdatePaintNodeData* data) override;
    void geometryChange(const QRectF& newGeometry, const QRectF& oldGeometry) override;
    void itemChange(ItemChange change, const ItemChangeData& value) override;

private:
    void relayout();
    QFont labelFont() const;

    int m_count{0};
    qreal m_size{18.0};
    qreal m_sidePadding{5.0};
    QColor m_borderColor{Qt::transparent};
    qreal m_borderWidth{0.0};
    int m_fontPixelSize{0};
    int m_fontWeight{QFont::DemiBold};
};

}

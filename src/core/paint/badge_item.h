#pragma once

#include "drawn_item.h"

#include <QColor>
#include <QFont>

namespace Zalos::Core::Paint {

class BadgeItem : public DrawnItem {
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
    void setCount(int count) { assign(m_count, count, &BadgeItem::countChanged); }
    qreal badgeSize() const { return m_size; }
    void setBadgeSize(qreal size) { assign(m_size, size, &BadgeItem::badgeSizeChanged); }
    qreal sidePadding() const { return m_sidePadding; }
    void setSidePadding(qreal padding) { assign(m_sidePadding, padding, &BadgeItem::sidePaddingChanged); }
    int fontPixelSize() const;
    void setFontPixelSize(int pixels) { assign(m_fontPixelSize, pixels, &BadgeItem::fontChanged); }
    void resetFontPixelSize() { setFontPixelSize(0); }
    int fontWeight() const { return m_fontWeight; }
    void setFontWeight(int weight) { assign(m_fontWeight, weight, &BadgeItem::fontChanged); }
    QColor borderColor() const { return m_borderColor; }
    void setBorderColor(const QColor& color) { assign(m_borderColor, color, &BadgeItem::borderChanged); }
    qreal borderWidth() const { return m_borderWidth; }
    void setBorderWidth(qreal width) { assign(m_borderWidth, width, &BadgeItem::borderChanged); }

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
    bool ready() const override { return true; }
    void measure() final;
    QSGNode* updatePaintNode(QSGNode* oldNode, UpdatePaintNodeData* data) override;

private:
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

#pragma once

#include "pressable_item.h"

#include <QColor>
#include <QFont>

namespace Zalos::Core::Paint {

class TileItem : public PressableItem {
    Q_OBJECT
    QML_NAMED_ELEMENT(ZTile)
    Q_PROPERTY(QColor color READ color WRITE setColor NOTIFY colorChanged FINAL)
    Q_PROPERTY(QColor hoverColor READ hoverColor WRITE setHoverColor NOTIFY hoverColorChanged FINAL)
    Q_PROPERTY(QColor selectedColor READ selectedColor WRITE setSelectedColor NOTIFY selectedColorChanged FINAL)
    Q_PROPERTY(QColor borderColor READ borderColor WRITE setBorderColor NOTIFY borderColorChanged FINAL)
    Q_PROPERTY(QColor selectedBorderColor READ selectedBorderColor WRITE setSelectedBorderColor NOTIFY selectedBorderColorChanged FINAL)
    Q_PROPERTY(QColor textColor READ textColor WRITE setTextColor NOTIFY textColorChanged FINAL)
    Q_PROPERTY(QColor hoverTextColor READ hoverTextColor WRITE setHoverTextColor NOTIFY hoverTextColorChanged FINAL)
    Q_PROPERTY(QColor selectedTextColor READ selectedTextColor WRITE setSelectedTextColor NOTIFY selectedTextColorChanged FINAL)
    Q_PROPERTY(QColor iconColor READ iconColor WRITE setIconColor NOTIFY iconColorChanged FINAL)
    Q_PROPERTY(qreal borderWidth READ borderWidth WRITE setBorderWidth NOTIFY borderWidthChanged FINAL)
    Q_PROPERTY(qreal selectedBorderWidth READ selectedBorderWidth WRITE setSelectedBorderWidth NOTIFY selectedBorderWidthChanged FINAL)
    Q_PROPERTY(qreal radius READ radius WRITE setRadius NOTIFY radiusChanged FINAL)
    Q_PROPERTY(qreal leftInset READ leftInset WRITE setLeftInset NOTIFY leftInsetChanged FINAL)
    Q_PROPERTY(qreal rightInset READ rightInset WRITE setRightInset NOTIFY rightInsetChanged FINAL)
    Q_PROPERTY(qreal itemSpacing READ itemSpacing WRITE setItemSpacing NOTIFY itemSpacingChanged FINAL)
    Q_PROPERTY(QString text READ text WRITE setText NOTIFY textChanged FINAL)
    Q_PROPERTY(QString detail READ detail WRITE setDetail NOTIFY detailChanged FINAL)
    Q_PROPERTY(QString fontFamily READ fontFamily WRITE setFontFamily NOTIFY fontFamilyChanged FINAL)
    Q_PROPERTY(QString iconName READ iconName WRITE setIconName NOTIFY iconNameChanged FINAL)
    Q_PROPERTY(int fontPx READ fontPx WRITE setFontPx NOTIFY fontPxChanged FINAL)
    Q_PROPERTY(int detailFontPx READ detailFontPx WRITE setDetailFontPx NOTIFY detailFontPxChanged FINAL)
    Q_PROPERTY(int iconSize READ iconSize WRITE setIconSize NOTIFY iconSizeChanged FINAL)
    Q_PROPERTY(bool selected READ selected WRITE setSelected NOTIFY selectedChanged FINAL)
    Q_PROPERTY(bool highlighted READ highlighted WRITE setHighlighted NOTIFY highlightedChanged FINAL)
    Q_PROPERTY(bool reusing READ reusing WRITE setReusing NOTIFY reusingChanged FINAL)
    Q_PROPERTY(bool leftAligned READ leftAligned WRITE setLeftAligned NOTIFY leftAlignedChanged FINAL)
    Q_PROPERTY(int fontWeight READ fontWeight WRITE setFontWeight NOTIFY fontWeightChanged FINAL)
    Q_PROPERTY(bool available READ available WRITE setAvailable NOTIFY availableChanged FINAL)
    Q_PROPERTY(bool boldWhenSelected READ boldWhenSelected WRITE setBoldWhenSelected NOTIFY boldWhenSelectedChanged FINAL)
    Q_PROPERTY(bool elideMiddle READ elideMiddle WRITE setElideMiddle NOTIFY elideMiddleChanged FINAL)

public:
    struct Parts {
        QRectF icon;
        QRectF text;
        QRectF detail;
    };

    explicit TileItem(QQuickItem* parent = nullptr);
    ~TileItem() override = default;

    const Parts& layoutParts() const { return m_parts; }
    QColor fillNow() const;
    QColor inkNow() const;
    QColor borderNow() const;
    qreal borderWidthNow() const;

    QColor color() const { return m_color; }
    void setColor(const QColor& value) { assign(m_color, value, &TileItem::colorChanged); }
    QColor hoverColor() const { return m_hoverColor; }
    void setHoverColor(const QColor& value) { assign(m_hoverColor, value, &TileItem::hoverColorChanged); }
    QColor selectedColor() const { return m_selectedColor; }
    void setSelectedColor(const QColor& value) { assign(m_selectedColor, value, &TileItem::selectedColorChanged); }
    QColor borderColor() const { return m_borderColor; }
    void setBorderColor(const QColor& value) { assign(m_borderColor, value, &TileItem::borderColorChanged); }
    QColor selectedBorderColor() const { return m_selectedBorderColor; }
    void setSelectedBorderColor(const QColor& value) { assign(m_selectedBorderColor, value, &TileItem::selectedBorderColorChanged); }
    QColor textColor() const { return m_textColor; }
    void setTextColor(const QColor& value) { assign(m_textColor, value, &TileItem::textColorChanged); }
    QColor hoverTextColor() const { return m_hoverTextColor; }
    void setHoverTextColor(const QColor& value) { assign(m_hoverTextColor, value, &TileItem::hoverTextColorChanged); }
    QColor selectedTextColor() const { return m_selectedTextColor; }
    void setSelectedTextColor(const QColor& value) { assign(m_selectedTextColor, value, &TileItem::selectedTextColorChanged); }
    QColor iconColor() const { return m_iconColor; }
    void setIconColor(const QColor& value) { assign(m_iconColor, value, &TileItem::iconColorChanged); }
    qreal borderWidth() const { return m_borderWidth; }
    void setBorderWidth(qreal value) { assign(m_borderWidth, value, &TileItem::borderWidthChanged); }
    qreal selectedBorderWidth() const { return m_selectedBorderWidth; }
    void setSelectedBorderWidth(qreal value) { assign(m_selectedBorderWidth, value, &TileItem::selectedBorderWidthChanged); }
    qreal radius() const { return m_radius; }
    void setRadius(qreal value) { assign(m_radius, value, &TileItem::radiusChanged); }
    qreal leftInset() const { return m_leftInset; }
    void setLeftInset(qreal value) { assign(m_leftInset, value, &TileItem::leftInsetChanged); }
    qreal rightInset() const { return m_rightInset; }
    void setRightInset(qreal value) { assign(m_rightInset, value, &TileItem::rightInsetChanged); }
    qreal itemSpacing() const { return m_itemSpacing; }
    void setItemSpacing(qreal value) { assign(m_itemSpacing, value, &TileItem::itemSpacingChanged); }
    QString text() const { return m_text; }
    void setText(const QString& value) { assign(m_text, value, &TileItem::textChanged); }
    QString detail() const { return m_detail; }
    void setDetail(const QString& value) { assign(m_detail, value, &TileItem::detailChanged); }
    QString fontFamily() const { return m_fontFamily; }
    void setFontFamily(const QString& value) { assign(m_fontFamily, value, &TileItem::fontFamilyChanged); }
    QString iconName() const { return m_iconName; }
    void setIconName(const QString& value) { assign(m_iconName, value, &TileItem::iconNameChanged); }
    int fontPx() const { return m_fontPx; }
    void setFontPx(int value) { assign(m_fontPx, value, &TileItem::fontPxChanged); }
    int detailFontPx() const { return m_detailFontPx; }
    void setDetailFontPx(int value) { assign(m_detailFontPx, value, &TileItem::detailFontPxChanged); }
    int iconSize() const { return m_iconSize; }
    void setIconSize(int value) { assign(m_iconSize, value, &TileItem::iconSizeChanged); }
    bool selected() const { return m_selected; }
    void setSelected(bool value) { assign(m_selected, value, &TileItem::selectedChanged); }
    bool highlighted() const { return m_highlighted; }
    void setHighlighted(bool value) { assign(m_highlighted, value, &TileItem::highlightedChanged); }
    bool reusing() const { return m_reusing; }
    void setReusing(bool value) { assign(m_reusing, value, &TileItem::reusingChanged); }
    bool leftAligned() const { return m_leftAligned; }
    void setLeftAligned(bool value) { assign(m_leftAligned, value, &TileItem::leftAlignedChanged); }
    int fontWeight() const { return m_fontWeight; }
    void setFontWeight(int value) { assign(m_fontWeight, value, &TileItem::fontWeightChanged); }
    bool available() const { return m_available; }
    void setAvailable(bool available);
    bool boldWhenSelected() const { return m_boldWhenSelected; }
    void setBoldWhenSelected(bool value) { assign(m_boldWhenSelected, value, &TileItem::boldWhenSelectedChanged); }
    bool elideMiddle() const { return m_elideMiddle; }
    void setElideMiddle(bool value) { assign(m_elideMiddle, value, &TileItem::elideMiddleChanged); }

signals:
    void colorChanged();
    void hoverColorChanged();
    void selectedColorChanged();
    void borderColorChanged();
    void selectedBorderColorChanged();
    void textColorChanged();
    void hoverTextColorChanged();
    void selectedTextColorChanged();
    void iconColorChanged();
    void borderWidthChanged();
    void selectedBorderWidthChanged();
    void radiusChanged();
    void leftInsetChanged();
    void rightInsetChanged();
    void itemSpacingChanged();
    void textChanged();
    void detailChanged();
    void fontFamilyChanged();
    void iconNameChanged();
    void fontPxChanged();
    void detailFontPxChanged();
    void iconSizeChanged();
    void selectedChanged();
    void highlightedChanged();
    void reusingChanged();
    void leftAlignedChanged();
    void fontWeightChanged();
    void availableChanged();
    void boldWhenSelectedChanged();
    void elideMiddleChanged();

protected:
    void activate() override;
    void measure() override;
    void stateChanged() override;
    Access access() const override { return {QAccessible::Button, m_text.isEmpty() ? tooltip() : m_text}; }
    void paintBack(QSGNode* parent, qreal dpr) const override;
    void paintFront(QSGNode* parent, qreal dpr) const override;

private:
    bool hot() const { return m_highlighted || (hovered() && !m_reusing && m_available && isEnabled()); }
    QFont textFont(bool bold) const;
    QFont detailFont() const;

    Parts m_parts;
    QColor m_color;
    QColor m_hoverColor;
    QColor m_selectedColor;
    QColor m_borderColor;
    QColor m_selectedBorderColor;
    QColor m_textColor;
    QColor m_hoverTextColor;
    QColor m_selectedTextColor;
    QColor m_iconColor;
    QString m_text;
    QString m_detail;
    QString m_fontFamily;
    QString m_iconName;
    qreal m_borderWidth{0.0};
    qreal m_selectedBorderWidth{-1.0};
    qreal m_radius{0.0};
    qreal m_leftInset{0.0};
    qreal m_rightInset{0.0};
    qreal m_itemSpacing{0.0};
    int m_fontPx{0};
    int m_detailFontPx{0};
    int m_iconSize{16};
    int m_fontWeight{QFont::Normal};
    bool m_selected{false};
    bool m_highlighted{false};
    bool m_reusing{false};
    bool m_leftAligned{false};
    bool m_available{true};
    bool m_boldWhenSelected{false};
    bool m_elideMiddle{false};
};

}

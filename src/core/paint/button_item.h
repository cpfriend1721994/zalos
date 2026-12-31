#pragma once

#include "pressable_item.h"

#include <QColor>
#include <QFont>
#include <QString>

namespace Zalos::Core::Paint {

class IconButtonItem : public PressableItem {
    Q_OBJECT
    QML_NAMED_ELEMENT(ZIconButton)
    Q_PROPERTY(QString iconName READ iconName WRITE setIconName NOTIFY iconNameChanged FINAL)
    Q_PROPERTY(int iconSize READ iconSize WRITE setIconSize NOTIFY iconSizeChanged FINAL)
    Q_PROPERTY(qreal iconShift READ iconShift WRITE setIconShift NOTIFY iconShiftChanged FINAL)
    Q_PROPERTY(QColor iconColor READ iconColor WRITE setIconColor NOTIFY iconColorChanged FINAL)
    Q_PROPERTY(bool iconFilled READ iconFilled WRITE setIconFilled NOTIFY iconFilledChanged FINAL)
    Q_PROPERTY(bool highlighted READ highlighted WRITE setHighlighted NOTIFY highlightedChanged FINAL)
    Q_PROPERTY(bool pressTint READ pressTint WRITE setPressTint NOTIFY pressTintChanged FINAL)
    Q_PROPERTY(qreal pressedScale READ pressedScale WRITE setPressedScale NOTIFY pressedScaleChanged FINAL)
    Q_PROPERTY(qreal hoverScale READ hoverScale WRITE setHoverScale NOTIFY hoverScaleChanged FINAL)
    Q_PROPERTY(qreal radius READ radius WRITE setRadius NOTIFY radiusChanged FINAL)
    Q_PROPERTY(QColor color READ color WRITE setColor NOTIFY colorChanged FINAL)
    Q_PROPERTY(QColor hoverColor READ hoverColor WRITE setHoverColor NOTIFY hoverColorChanged FINAL)
    Q_PROPERTY(bool hoverMuted READ hoverMuted WRITE setHoverMuted NOTIFY hoverMutedChanged FINAL)
    Q_PROPERTY(QColor mutedColor READ mutedColor WRITE setMutedColor NOTIFY mutedColorChanged FINAL)
    Q_PROPERTY(QColor borderColor READ borderColor WRITE setBorderColor NOTIFY borderColorChanged FINAL)
    Q_PROPERTY(qreal borderWidth READ borderWidth WRITE setBorderWidth NOTIFY borderWidthChanged FINAL)
    Q_PROPERTY(bool overlayStyle READ overlayStyle WRITE setOverlayStyle NOTIFY overlayStyleChanged FINAL)
    Q_PROPERTY(QString tooltip READ tooltip WRITE setTooltip NOTIFY tooltipChanged FINAL)
    Q_PROPERTY(int tooltipDelay READ tooltipDelay WRITE setTooltipDelay NOTIFY tooltipDelayChanged FINAL)
    Q_PROPERTY(int fadeDuration READ fadeDuration WRITE setFadeDuration NOTIFY fadeDurationChanged FINAL)

public:
    explicit IconButtonItem(QQuickItem* parent = nullptr);
    ~IconButtonItem() override;

    QString iconName() const { return m_iconName; }
    void setIconName(const QString& name) { assign(m_iconName, name, &IconButtonItem::iconNameChanged); }
    int iconSize() const { return m_iconSize; }
    void setIconSize(int size) { assign(m_iconSize, size, &IconButtonItem::iconSizeChanged); }
    qreal iconShift() const { return m_iconShift; }
    void setIconShift(qreal shift) { assign(m_iconShift, shift, &IconButtonItem::iconShiftChanged); }
    QColor iconColor() const;
    void setIconColor(const QColor& color) { assign(m_iconColor, color, &IconButtonItem::iconColorChanged); }
    bool iconFilled() const { return m_iconFilled; }
    void setIconFilled(bool filled) { assign(m_iconFilled, filled, &IconButtonItem::iconFilledChanged); }
    bool highlighted() const { return m_highlighted; }
    void setHighlighted(bool highlighted) { assign(m_highlighted, highlighted, &IconButtonItem::highlightedChanged); }
    bool pressTint() const { return m_pressTint; }
    void setPressTint(bool tint) { assign(m_pressTint, tint, &IconButtonItem::pressTintChanged); }
    qreal pressedScale() const { return m_pressedScale; }
    void setPressedScale(qreal scale) { assign(m_pressedScale, scale, &IconButtonItem::pressedScaleChanged); }
    qreal hoverScale() const { return m_hoverScale; }
    void setHoverScale(qreal scale) { assign(m_hoverScale, scale, &IconButtonItem::hoverScaleChanged); }
    qreal radius() const { return m_radius < 0.0 ? width() / 2.0 : m_radius; }
    void setRadius(qreal radius) { assign(m_radius, radius, &IconButtonItem::radiusChanged); }
    QColor color() const;
    void setColor(const QColor& color) { assign(m_color, color, &IconButtonItem::colorChanged); }
    QColor hoverColor() const;
    void setHoverColor(const QColor& color) { assign(m_hoverColor, color, &IconButtonItem::hoverColorChanged); }
    bool hoverMuted() const { return m_hoverMuted; }
    void setHoverMuted(bool muted);
    QColor mutedColor() const { return m_mutedColor; }
    void setMutedColor(const QColor& color) { assign(m_mutedColor, color, &IconButtonItem::mutedColorChanged); }
    QColor borderColor() const { return m_borderColor; }
    void setBorderColor(const QColor& color) { assign(m_borderColor, color, &IconButtonItem::borderColorChanged); }
    qreal borderWidth() const { return m_borderWidth; }
    void setBorderWidth(qreal width) { assign(m_borderWidth, width, &IconButtonItem::borderWidthChanged); }
    bool overlayStyle() const { return m_overlayStyle; }
    void setOverlayStyle(bool overlay);
    QString tooltip() const { return m_tooltip; }
    void setTooltip(const QString& tooltip);
    int tooltipDelay() const { return m_tooltipDelay; }
    void setTooltipDelay(int delay);
    int fadeDuration() const { return m_fadeDuration; }
    void setFadeDuration(int duration);

signals:
    void iconNameChanged();
    void iconSizeChanged();
    void iconShiftChanged();
    void iconColorChanged();
    void iconFilledChanged();
    void highlightedChanged();
    void pressTintChanged();
    void pressedScaleChanged();
    void hoverScaleChanged();
    void radiusChanged();
    void colorChanged();
    void hoverColorChanged();
    void hoverMutedChanged();
    void mutedColorChanged();
    void borderColorChanged();
    void borderWidthChanged();
    void overlayStyleChanged();
    void tooltipChanged();
    void tooltipDelayChanged();
    void fadeDurationChanged();

protected:
    void measure() override;
    void stateChanged() override;
    void frame() override;
    Access access() const override { return {QAccessible::Button, m_tooltip.isEmpty() ? m_iconName : m_tooltip}; }
    bool animating() const override { return m_scale.running() || m_muting.running() || PressableItem::animating(); }
    qreal touchMargin() const override;
    void paintBack(QSGNode* parent, qreal dpr) const override;
    void patchBack(QSGNode* back) const override;
    void paintFront(QSGNode* parent, qreal dpr) const override;

private:
    qreal overlayOpacity() const;
    void syncTooltip();

    QString m_iconName;
    QString m_tooltip;
    QColor m_iconColor;
    QColor m_color;
    QColor m_hoverColor;
    QColor m_mutedColor;
    QColor m_borderColor;
    Tween m_scale{Tween::Curve::Linear, 1.0};
    Tween m_muting;
    qreal m_pressedScale{0.92};
    qreal m_hoverScale{1.0};
    qreal m_radius{-1.0};
    qreal m_borderWidth{0.0};
    qreal m_iconShift{0.0};
    int m_iconSize{18};
    int m_fadeDuration{0};
    int m_tooltipDelay{350};
    bool m_iconFilled{true};
    bool m_highlighted{false};
    bool m_pressTint{true};
    bool m_tinted{false};
    bool m_hoverMuted{false};
    bool m_overlayStyle{false};
};

class ButtonItem : public PressableItem {
    Q_OBJECT
    QML_NAMED_ELEMENT(ZButton)
    Q_PROPERTY(QString text READ text WRITE setText NOTIFY textChanged FINAL)
    Q_PROPERTY(QString variant READ variant WRITE setVariant NOTIFY variantChanged FINAL)
    Q_PROPERTY(QString iconName READ iconName WRITE setIconName NOTIFY iconNameChanged FINAL)
    Q_PROPERTY(bool active READ active WRITE setActive NOTIFY activeChanged FINAL)
    Q_PROPERTY(int fontPx READ fontPx WRITE setFontPx NOTIFY fontPxChanged FINAL)

public:
    struct Colors {
        QColor fill;
        QColor hover;
        QColor text;
        QColor border;
    };

    explicit ButtonItem(QQuickItem* parent = nullptr);
    ~ButtonItem() override = default;

    Colors colors() const;

    QString text() const { return m_text; }
    void setText(const QString& text) { assign(m_text, text, &ButtonItem::textChanged); }
    QString variant() const { return m_variant; }
    void setVariant(const QString& variant);
    QString iconName() const { return m_iconName; }
    void setIconName(const QString& name) { assign(m_iconName, name, &ButtonItem::iconNameChanged); }
    bool active() const { return m_active; }
    void setActive(bool active) { assign(m_active, active, &ButtonItem::activeChanged); }
    int fontPx() const { return m_fontPx; }
    void setFontPx(int px) { assign(m_fontPx, px, &ButtonItem::fontPxChanged); }

signals:
    void textChanged();
    void variantChanged();
    void iconNameChanged();
    void activeChanged();
    void fontPxChanged();

protected:
    void measure() override;
    void stateChanged() override;
    void frame() override;
    Access access() const override { return {QAccessible::PushButton, m_text}; }
    bool animating() const override { return m_tint.running(); }
    void paintBack(QSGNode* parent, qreal dpr) const override;
    void patchBack(QSGNode* back) const override;
    void paintFront(QSGNode* parent, qreal dpr) const override;

private:
    bool isChip() const { return m_variant.startsWith(QLatin1String("chip")); }
    bool isOverlay() const { return m_variant.startsWith(QLatin1String("overlay")); }
    bool isFlatOverlay() const { return m_variant == QLatin1String("overlayFlat"); }
    bool takesFocus() const { return !isChip() && !isFlatOverlay(); }
    QFont labelFont() const;

    QString m_text;
    QString m_variant{QStringLiteral("primary")};
    QString m_iconName;
    Tween m_tint;
    int m_fontPx{0};
    bool m_active{false};
};

}

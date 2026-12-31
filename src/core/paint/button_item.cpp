#include "button_item.h"

#include "platform/input_activity.h"
#include "scene_paint.h"
#include "platform/theme_manager.h"
#include "platform/tooltip_controller.h"

#include <QSGNode>

namespace Zalos::Core::Paint {

using Platform::ThemeManager;
using Platform::TooltipController;
using Platform::InputActivity;

namespace {

constexpr int kIconButtonSide = 32;
constexpr int kTouchSide = 44;
constexpr int kPressMs = 100;
constexpr int kGrowMs = 120;
constexpr int kTintMs = 120;
constexpr int kButtonHeight = 34;
constexpr int kButtonMinWidth = 72;
constexpr int kButtonPadding = 24;
constexpr int kButtonIcon = 16;
constexpr int kButtonSpacing = 6;
constexpr int kButtonRadius = 6;
constexpr int kChipHeight = 28;
constexpr int kChipPadding = 20;
constexpr int kOverlayPadding = 20;
constexpr int kOverlayFlatHeight = 36;

QColor overlayWhite(int alpha) { return QColor(255, 255, 255, alpha); }

}

IconButtonItem::IconButtonItem(QQuickItem* parent) : PressableItem(parent) {
    setActiveFocusOnTab(true);
    connect(this, &PressableItem::hoveredChanged, this, &IconButtonItem::syncTooltip);
}

IconButtonItem::~IconButtonItem() {
    if (auto* tips = TooltipController::s_instance) tips->hide(this);
}

void IconButtonItem::syncTooltip() {
    auto* tips = TooltipController::s_instance;
    if (!tips) return;
    if (hovered()) tips->show(this, m_tooltip, m_tooltipDelay);
    else tips->hide(this);
}

void IconButtonItem::setTooltip(const QString& tooltip) {
    if (m_tooltip == tooltip) return;
    m_tooltip = tooltip;
    if (hovered()) syncTooltip();
    syncAccess();
    emit tooltipChanged();
}

void IconButtonItem::setTooltipDelay(int delay) {
    if (m_tooltipDelay == delay) return;
    m_tooltipDelay = delay;
    emit tooltipDelayChanged();
}

QColor IconButtonItem::iconColor() const {
    if (m_iconColor.isValid()) return m_iconColor;
    if (m_overlayStyle) return Qt::white;
    if (!ThemeManager::s_instance) return m_iconColor;
    return ThemeManager::s_instance->textColor();
}

QColor IconButtonItem::hoverColor() const {
    return m_overlayStyle && !m_hoverColor.isValid() ? overlayWhite(46) : m_hoverColor;
}

QColor IconButtonItem::color() const {
    if (const QColor hover = hoverColor(); hover.isValid()) {
        QColor idle = m_color;
        if (!idle.isValid()) {
            idle = hover;
            idle.setAlpha(0);
        }
        return ScenePaint::blend(idle, hover, (pressed() ? 1.0 : hoverProgress()) * (1.0 - m_muting.value()));
    }
    const auto* theme = ThemeManager::s_instance;
    if (m_color.isValid() || !theme) return m_color;
    if (m_pressTint && pressed()) return theme->selectedColor();
    if (m_highlighted) return theme->hoverColor();
    return ScenePaint::blend(theme->hoverClearColor(), theme->hoverColor(), hoverProgress());
}

void IconButtonItem::setOverlayStyle(bool overlay) {
    if (!assign(m_overlayStyle, overlay, &IconButtonItem::overlayStyleChanged)) return;
    setPressedScale(overlay ? 1.0 : 0.92);
    setActiveFocusOnTab(!overlay);
}

void IconButtonItem::setFadeDuration(int duration) {
    if (m_fadeDuration == duration) return;
    m_fadeDuration = duration;
    setHoverFade(duration);
    emit fadeDurationChanged();
}

void IconButtonItem::setHoverMuted(bool muted) {
    if (m_hoverMuted == muted) return;
    m_hoverMuted = muted;
    run(m_muting, muted ? 1.0 : 0.0, m_fadeDuration);
    update();
    emit hoverMutedChanged();
}

qreal IconButtonItem::touchMargin() const {
    if (!InputActivity::s_instance || !InputActivity::s_instance->touchActive()) return 0.0;
    return qMax(0.0, ScenePaint::dp(kTouchSide) - width()) / 2.0;
}

void IconButtonItem::measure() {
    const int side = ScenePaint::dp(kIconButtonSide);
    setImplicitSize(side, side);
}

void IconButtonItem::stateChanged() {
    run(m_scale, pressed() ? m_pressedScale : (hovered() ? m_hoverScale : 1.0), m_hoverScale > 1.0 ? kGrowMs : kPressMs);
    setScale(m_scale.value());
    const bool tinted = m_pressTint && pressed();
    const bool fades = hoverColor().isValid() || (!m_color.isValid() && !m_highlighted && !tinted);
    if (fades && tinted == m_tinted) update();
    else repaintBack();
    m_tinted = tinted;
}

void IconButtonItem::frame() {
    setScale(m_scale.value());
    if (PressableItem::animating() || m_fadeDuration > 0) update();
}

qreal IconButtonItem::overlayOpacity() const {
    if (hoverColor().isValid()) return (pressed() ? 1.0 : hoverProgress()) * (1.0 - m_muting.value());
    const auto* theme = ThemeManager::s_instance;
    if (!m_color.isValid() && theme && !(m_pressTint && pressed()) && !m_highlighted) return hoverProgress();
    return 0.0;
}

void IconButtonItem::paintBack(QSGNode* parent, qreal dpr) const {
    const auto* theme = ThemeManager::s_instance;
    const bool focused = hasActiveFocus();
    const QColor border = focused && theme ? theme->accentColor() : m_borderColor;
    const qreal borderWidth = focused ? 2.0 : m_borderWidth;
    const qreal r = radius();

    QColor idle;
    QColor overlay;
    if (hoverColor().isValid()) {
        idle = m_color;
        overlay = hoverColor();
    } else if (!m_color.isValid() && theme) {
        if (m_pressTint && pressed()) idle = theme->selectedColor();
        else if (m_highlighted) idle = theme->hoverColor();
        else {
            idle = theme->hoverClearColor();
            overlay = theme->hoverColor();
        }
    } else {
        idle = m_color;
    }

    if (idle.isValid() && idle.alpha() > 0) {
        ScenePaint::addBox(parent, window(), boundingRect(), {.fill = idle, .radius = r}, dpr);
    }
    const auto addFade = [&](const QColor& fill, qreal opacity) {
        auto* fade = new QSGOpacityNode;
        fade->setOpacity(opacity);
        ScenePaint::addBox(fade, window(), boundingRect(), {.fill = fill, .radius = r}, dpr);
        parent->appendChildNode(fade);
    };
    if (m_mutedColor.isValid()) addFade(m_mutedColor, m_muting.value());
    if (overlay.isValid() && overlay.alpha() > 0) addFade(overlay, overlayOpacity());
    if (borderWidth > 0.0 && border.alpha() > 0) {
        ScenePaint::addBox(parent, window(), boundingRect(),
                           {.fill = Qt::transparent, .radius = r, .border = border, .borderWidth = borderWidth}, dpr);
    }
}

void IconButtonItem::patchBack(QSGNode* back) const {
    bool muted = m_mutedColor.isValid();
    for (QSGNode* child = back->firstChild(); child; child = child->nextSibling()) {
        if (child->type() != QSGNode::OpacityNodeType) continue;
        static_cast<QSGOpacityNode*>(child)->setOpacity(muted ? m_muting.value() : overlayOpacity());
        muted = false;
    }
}

void IconButtonItem::paintFront(QSGNode* parent, qreal dpr) const {
    const int side = ScenePaint::dp(m_iconSize);
    const QSizeF size(side, side);
    ScenePaint::addIcon(parent, window(), m_iconName, iconColor(), QRectF(ScenePaint::centered(boundingRect().translated(m_iconShift, 0.0), size), size), dpr, m_iconFilled);
}

ButtonItem::ButtonItem(QQuickItem* parent) : PressableItem(parent) {
    setActiveFocusOnTab(true);
    setFocusOnPress(true);
}

void ButtonItem::setVariant(const QString& variant) {
    const bool tookFocus = takesFocus();
    if (!assign(m_variant, variant, &ButtonItem::variantChanged) || tookFocus == takesFocus()) return;
    setActiveFocusOnTab(!tookFocus);
    setFocusOnPress(!tookFocus);
}

QFont ButtonItem::labelFont() const {
    const bool small = isChip() || (isOverlay() && !isFlatOverlay());
    const int px = m_fontPx > 0 ? m_fontPx : small ? ScenePaint::fontPx(12, 9) : ScenePaint::fontPx(13, 10);
    if (isChip()) return ScenePaint::uiFont(px, m_active ? QFont::DemiBold : QFont::Normal);
    return ScenePaint::uiFont(px, small ? QFont::Medium : QFont::Normal);
}

ButtonItem::Colors ButtonItem::colors() const {
    const auto* theme = ThemeManager::s_instance;
    if (!theme) return {};
    const bool danger = m_variant == QLatin1String("danger");
    const bool secondary = m_variant == QLatin1String("secondary");
    Colors colors;
    if (m_variant == QLatin1String("tonal")) {
        colors = {theme->tonalButtonFillColor(), theme->tonalButtonHoverColor(), theme->tonalButtonTextColor(),
                  m_active ? theme->accentColor() : QColor(Qt::transparent)};
    } else if (isChip()) {
        const bool flat = m_variant == QLatin1String("chipFlat");
        const bool accentText = m_active || m_variant == QLatin1String("chipAccent");
        colors.fill = m_active ? theme->accentTonalColor() : flat ? theme->hoverColor() : theme->inputFillColor();
        colors.hover = m_active || flat ? colors.fill : theme->inputFillHoverColor();
        colors.text = accentText ? theme->accentTonalTextColor() : theme->textColor();
        colors.border = Qt::transparent;
    } else if (isFlatOverlay()) {
        const QColor fill = m_active ? theme->accentColor() : QColor(Qt::transparent);
        colors = {fill, m_active ? fill : overlayWhite(46), Qt::white, Qt::transparent};
    } else if (m_variant == QLatin1String("overlayLight")) {
        colors = {theme->controlFillColor(), theme->controlFillHoverColor(), theme->textColor(), theme->controlBorderColor()};
    } else if (isOverlay()) {
        colors = {overlayWhite(41), overlayWhite(69), Qt::white, overlayWhite(53)};
    } else if (danger) {
        colors = {theme->badgeColor(), theme->dangerHoverColor(), Qt::white, Qt::transparent};
    } else if (m_variant == QLatin1String("accent")) {
        colors = {theme->accentColor(), theme->accentHoverColor(), Qt::white, Qt::transparent};
    } else if (m_variant == QLatin1String("primary")) {
        colors = {theme->buttonFillColor(), theme->buttonHoverColor(), theme->buttonTextColor(), Qt::transparent};
    } else {
        colors = {secondary ? theme->secondaryButtonFillColor() : theme->buttonFillColor(),
                  secondary ? theme->secondaryButtonHoverColor() : theme->buttonHoverColor(), theme->secondaryButtonTextColor(),
                  secondary ? theme->secondaryButtonBorderColor() : QColor(Qt::transparent)};
    }
    if (!isEnabled() && theme->hasSystemButtonColor() && !danger && !isOverlay()) {
        colors.fill = theme->disabledButtonFillColor();
        colors.hover = colors.fill;
        colors.text = theme->disabledButtonTextColor();
    }
    return colors;
}

void ButtonItem::measure() {
    const auto* theme = ThemeManager::s_instance;
    const bool systemLook = theme && theme->hasSystemButtonColor() && m_variant != QLatin1String("danger");
    setOpacity(isEnabled() || systemLook ? 1.0 : 0.5);
    qreal content = ScenePaint::TextLine(m_text, labelFont()).width();
    if (!m_iconName.isEmpty()) content += ScenePaint::dp(kButtonIcon) + ScenePaint::dp(kButtonSpacing);
    if (isChip()) {
        setImplicitSize(content + ScenePaint::dp(kChipPadding), ScenePaint::dp(kChipHeight));
        return;
    }
    if (isOverlay()) {
        setImplicitSize(content + ScenePaint::dp(kOverlayPadding), ScenePaint::dp(isFlatOverlay() ? kOverlayFlatHeight : kButtonHeight));
        return;
    }
    setImplicitSize(qMax<qreal>(ScenePaint::dp(kButtonMinWidth), content + ScenePaint::dp(kButtonPadding)), ScenePaint::dp(kButtonHeight));
}

void ButtonItem::stateChanged() {
    run(m_tint, hovered() || pressed() ? 1.0 : 0.0, isChip() || isOverlay() ? 0 : kTintMs);
    update();
}

void ButtonItem::frame() {
    update();
}

void ButtonItem::paintBack(QSGNode* parent, qreal dpr) const {
    Colors look = colors();
    const bool ring = isOverlay() && !isFlatOverlay() && hasActiveFocus();
    if (ring && ThemeManager::s_instance) look.border = ThemeManager::s_instance->accentColor();
    const qreal radius = isChip() || isOverlay() ? height() / 2.0 : qreal(ScenePaint::dp(kButtonRadius));
    const qreal borderWidth = look.border.alpha() > 0 ? (ring ? 2.0 : 1.0) : 0.0;
    if (look.fill.alpha() > 0) ScenePaint::addBox(parent, window(), boundingRect(), {.fill = look.fill, .radius = radius}, dpr);
    if (look.hover != look.fill) {
        auto* fade = new QSGOpacityNode;
        fade->setOpacity(m_tint.value());
        ScenePaint::addBox(fade, window(), boundingRect(), {.fill = look.hover, .radius = radius}, dpr);
        parent->appendChildNode(fade);
    }
    if (borderWidth > 0.0) {
        ScenePaint::addBox(parent, window(), boundingRect(),
                           {.fill = Qt::transparent, .radius = radius, .border = look.border, .borderWidth = borderWidth}, dpr);
    }
}

void ButtonItem::patchBack(QSGNode* back) const {
    for (QSGNode* child = back->firstChild(); child; child = child->nextSibling()) {
        if (child->type() == QSGNode::OpacityNodeType) {
            static_cast<QSGOpacityNode*>(child)->setOpacity(m_tint.value());
            return;
        }
    }
}

void ButtonItem::paintFront(QSGNode* parent, qreal dpr) const {
    const QColor ink = colors().text;
    const qreal side = m_iconName.isEmpty() ? 0.0 : ScenePaint::dp(kButtonIcon);
    const qreal lead = m_iconName.isEmpty() ? 0.0 : side + ScenePaint::dp(kButtonSpacing);
    const ScenePaint::TextLine line(m_text, labelFont(), qMax(0.0, width() - lead));
    const QSizeF size(lead + line.width(), qMax(side, line.height()));
    const QRectF row(ScenePaint::centered(boundingRect(), size), size);
    if (side > 0.0) {
        const QRectF slot(row.x(), row.y(), side, row.height());
        ScenePaint::addIcon(parent, window(), m_iconName, ink, QRectF(ScenePaint::centered(slot, QSizeF(side, side)), QSizeF(side, side)), dpr);
    }
    if (m_text.isEmpty()) return;
    const QRectF slot(row.x() + lead, row.y(), line.width(), row.height());
    ScenePaint::addText(parent, window(), line, ScenePaint::centered(slot, QSizeF(line.width(), line.height())), ink);
}

}

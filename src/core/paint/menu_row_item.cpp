#include "menu_row_item.h"

#include "platform/input_activity.h"
#include "scene_paint.h"
#include "platform/theme_manager.h"
#include "platform/z_overlay.h"

#include <QQuickWindow>

namespace Zalos::Core::Paint {

using Platform::ThemeManager;
using Platform::InputActivity;

namespace {

constexpr int kMenuRowFadeMs = 120;
constexpr int kSpacing = 10;
constexpr int kMenuRowSideMargin = 10;
constexpr int kSheetWidth = 600;
constexpr int kDividerMargin = 3;
constexpr int kCaptionMargin = 4;
constexpr int kDotSide = 12;
constexpr int kCaptionDotGap = 8;

QFont labelFont() {
    return ScenePaint::uiFont(ScenePaint::fontPx(13, 10));
}

QFont shortcutFont() {
    return ScenePaint::uiFont(ScenePaint::fontPx(12, 9));
}

}

MenuRowItem::MenuRowItem(QQuickItem* parent) : PressableItem(parent) {
    setHoverFade(kMenuRowFadeMs);
    if (auto* input = InputActivity::s_instance) {
        connect(input, &InputActivity::touchActiveChanged, this, &MenuRowItem::refresh);
    }
}

void MenuRowItem::setEntry(const MenuEntry& entry) {
    if (m_entry == entry) return;
    m_entry = entry;
    setObjectName(entry.name);
    setIcon(entry.icon);
    setLabel(entry.label);
    setShortcut(entry.shortcut);
    setDotColor(entry.dot);
    setShowDot(entry.showDot);
    setDanger(entry.danger);
    setCheckable(entry.checkable);
    setChecked(entry.checked);
    setKeepsMenuOpen(entry.keepsOpen);
    setHasSubmenu(entry.submenu);
    setEnabled(entry.enabled && isAction());
    refresh();
    emit entryChanged();
}

QFont MenuRowItem::captionFont() const {
    const bool caption = m_entry.kind == MenuEntry::Kind::Caption;
    return ScenePaint::uiFont(caption ? ScenePaint::fontPx(12, 9) : ScenePaint::fontPx(13, 10), QFont::DemiBold);
}

MenuRowItem::Access MenuRowItem::access() const {
    if (m_entry.kind == MenuEntry::Kind::Divider) return {QAccessible::Separator, {}, false, false};
    if (!isAction()) return {QAccessible::StaticText, m_label, false, false};
    return {m_checkable ? QAccessible::CheckBox : QAccessible::MenuItem, m_label, m_checkable, m_checked};
}

void MenuRowItem::trigger() {
    if (!m_keepsMenuOpen && !m_hasSubmenu) Platform::ZOverlay::closeMenusAround(this);
    emit triggered();
}

void MenuRowItem::measure() {
    setOpacity(isEnabled() || !isAction() ? 1.0 : 0.45);
    if (m_entry.kind == MenuEntry::Kind::Divider) {
        setImplicitSize(0, 1 + 2 * ScenePaint::dp(kDividerMargin));
        return;
    }
    if (!isAction()) {
        const ScenePaint::TextLine line(m_label, captionFont());
        const int dot = m_showDot ? ScenePaint::dp(kDotSide) + ScenePaint::dp(kCaptionDotGap) : 0;
        setImplicitSize(line.width() + dot + 2 * ScenePaint::dp(kMenuRowSideMargin),
                        qCeil(line.height()) + 2 * ScenePaint::dp(kCaptionMargin));
        return;
    }
    const bool touchSheet = InputActivity::s_instance && InputActivity::s_instance->touchActive() && window()
                            && window()->width() < ScenePaint::dp(kSheetWidth);
    const int spacing = ScenePaint::dp(kSpacing);
    qreal content = ScenePaint::TextLine(m_label, labelFont()).width();
    if (m_showDot || !m_icon.isEmpty()) content += ScenePaint::dp(16) + spacing;
    if (!m_shortcut.isEmpty()) content += ScenePaint::TextLine(m_shortcut, shortcutFont()).width() + spacing;
    if (m_checkable) content += ScenePaint::dp(14) + spacing;
    if (m_hasSubmenu) content += ScenePaint::dp(16) + spacing;
    setImplicitSize(content + 2 * ScenePaint::dp(kMenuRowSideMargin), ScenePaint::dp(touchSheet ? 48 : 34));
}

MenuRowItem::Parts MenuRowItem::layoutParts() const {
    Parts parts;
    const int spacing = ScenePaint::dp(kSpacing);
    const auto box = [this](qreal left, qreal boxWidth, qreal boxHeight) {
        return QRectF(left, qRound((height() - boxHeight) / 2.0), boxWidth, boxHeight);
    };
    if (m_entry.kind == MenuEntry::Kind::Divider) return parts;
    qreal left = ScenePaint::dp(kMenuRowSideMargin);
    if (!isAction()) {
        if (m_showDot) {
            parts.dot = box(left, ScenePaint::dp(kDotSide), ScenePaint::dp(kDotSide));
            left += ScenePaint::dp(kDotSide) + ScenePaint::dp(kCaptionDotGap);
        }
        parts.label = box(left, qMax(0.0, width() - ScenePaint::dp(kMenuRowSideMargin) - left),
                          ScenePaint::TextLine(QStringLiteral(" "), captionFont()).height());
        return parts;
    }
    qreal right = width() - ScenePaint::dp(kMenuRowSideMargin);
    const int side = ScenePaint::dp(16);
    if (m_showDot || !m_icon.isEmpty()) {
        (m_showDot ? parts.dot : parts.icon) = box(left, side, side);
        left += side + spacing;
    }
    if (m_hasSubmenu) {
        parts.arrow = box(right - side, side, side);
        right -= side + spacing;
    }
    if (m_checkable) {
        const int check = ScenePaint::dp(14);
        parts.check = box(right - check, check, check);
        right -= check + spacing;
    }
    if (!m_shortcut.isEmpty()) {
        const ScenePaint::TextLine line(m_shortcut, shortcutFont());
        parts.shortcut = box(right - line.width(), line.width(), line.height());
        right -= line.width() + spacing;
    }
    parts.label = box(left, qMax(0.0, right - left), ScenePaint::TextLine(QStringLiteral(" "), labelFont()).height());
    return parts;
}

void MenuRowItem::itemChange(ItemChange change, const ItemChangeData& value) {
    PressableItem::itemChange(change, value);
    if (change != ItemSceneChange) return;
    disconnect(m_windowWidth);
    if (!value.window) return;
    m_windowWidth = connect(value.window, &QWindow::widthChanged, this, [this]() {
        if (InputActivity::s_instance && InputActivity::s_instance->touchActive()) refresh();
    });
}

void MenuRowItem::paintBack(QSGNode* parent, qreal dpr) const {
    const auto* theme = ThemeManager::s_instance;
    const qreal progress = hoverProgress();
    noteOverlay(progress > 0.0);
    if (m_entry.kind == MenuEntry::Kind::Divider) {
        ScenePaint::addBox(parent, window(), QRectF(0, ScenePaint::dp(kDividerMargin), width(), 1),
                           {.fill = theme->popupBorderColor()}, dpr);
        return;
    }
    if (progress <= 0.0 || !isAction()) return;
    auto* fade = new QSGOpacityNode;
    fade->setOpacity(progress);
    ScenePaint::addBox(fade, window(), boundingRect(), {.fill = theme->hoverColor(), .radius = qreal(ScenePaint::dp(6))}, dpr);
    parent->appendChildNode(fade);
}

void MenuRowItem::patchBack(QSGNode* back) const {
    QSGNode* fade = back->firstChild();
    if (fade && fade->type() == QSGNode::OpacityNodeType) static_cast<QSGOpacityNode*>(fade)->setOpacity(hoverProgress());
}

void MenuRowItem::paintFront(QSGNode* parent, qreal dpr) const {
    const auto* theme = ThemeManager::s_instance;
    const Parts parts = layoutParts();
    const QColor muted = theme->secondaryTextColor();
    if (!parts.dot.isEmpty()) {
        const QSizeF dot(ScenePaint::dp(kDotSide), ScenePaint::dp(kDotSide));
        ScenePaint::addBox(parent, window(), QRectF(ScenePaint::centered(parts.dot, dot), dot),
                           {.fill = m_dotColor, .radius = dot.width() / 2.0, .border = theme->borderColor(),
                            .borderWidth = m_dotColor.alpha() == 0 ? 1.0 : 0.0}, dpr);
    }
    if (!parts.icon.isEmpty()) {
        ScenePaint::addIcon(parent, window(), m_icon, m_danger ? theme->badgeColor() : theme->iconColor(), parts.icon, dpr);
    }
    if (!m_label.isEmpty() && parts.label.width() > 0.0) {
        const QColor plain = m_entry.kind == MenuEntry::Kind::Caption ? muted : theme->textColor();
        ScenePaint::addText(parent, window(), ScenePaint::TextLine(m_label, isAction() ? labelFont() : captionFont(), parts.label.width()),
                            parts.label.topLeft(), m_danger ? theme->badgeColor() : plain);
    }
    if (!parts.shortcut.isEmpty()) {
        ScenePaint::addText(parent, window(), ScenePaint::TextLine(m_shortcut, shortcutFont()), parts.shortcut.topLeft(), muted);
    }
    if (m_checked && !parts.check.isEmpty()) {
        ScenePaint::addIcon(parent, window(), QStringLiteral("check"), theme->uiLinkColor(), parts.check, dpr);
    }
    if (!parts.arrow.isEmpty()) {
        ScenePaint::addIcon(parent, window(), QStringLiteral("chevron_right"), muted, parts.arrow, dpr);
    }
}

}

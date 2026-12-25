#include "menu_row_item.h"

#include "input_activity.h"
#include "scene_paint.h"
#include "theme_manager.h"

#include <QCursor>
#include <QMouseEvent>
#include <QQuickWindow>
#include <QSGNode>
#include <QTimerEvent>

namespace Zalos::Core::Platform {

namespace {

constexpr int kFadeMs = 120;
constexpr int kFrameMs = 16;
constexpr int kSpacing = 10;
constexpr int kSideMargin = 10;
constexpr int kSheetWidth = 600;

struct MenuRowNode : QSGTransformNode {
    QSGOpacityNode* hover{nullptr};
    QSGNode* content{nullptr};
};

QFont labelFont() {
    return ScenePaint::uiFont(ScenePaint::fontPx(13, 10));
}

QFont shortcutFont() {
    return ScenePaint::uiFont(ScenePaint::fontPx(12, 9));
}

}

MenuRowItem::MenuRowItem(QQuickItem* parent) : QQuickItem(parent) {
    setFlag(ItemHasContents, true);
    setAcceptHoverEvents(true);
    setAcceptedMouseButtons(Qt::LeftButton);
    setCursor(Qt::PointingHandCursor);
    if (auto* theme = ThemeManager::s_instance) {
        connect(theme, &ThemeManager::uiScaleChanged, this, &MenuRowItem::refresh);
        connect(theme, &ThemeManager::systemFontFamilyChanged, this, &MenuRowItem::refresh);
        connect(theme, &ThemeManager::themeColorsChanged, this, &MenuRowItem::refresh);
    }
    if (auto* input = InputActivity::s_instance) {
        connect(input, &InputActivity::touchActiveChanged, this, &MenuRowItem::refresh);
    }
}

void MenuRowItem::componentComplete() {
    QQuickItem::componentComplete();
    refresh();
}

void MenuRowItem::refresh() {
    m_contentDirty = true;
    if (!isComponentComplete()) return;
    const bool touchSheet = InputActivity::s_instance && InputActivity::s_instance->touchActive() && window()
                            && window()->width() < ScenePaint::dp(kSheetWidth);
    const int spacing = ScenePaint::dp(kSpacing);
    qreal content = ScenePaint::TextLine(m_label, labelFont()).width();
    if (m_showDot || !m_icon.isEmpty()) content += ScenePaint::dp(16) + spacing;
    if (!m_shortcut.isEmpty()) content += ScenePaint::TextLine(m_shortcut, shortcutFont()).width() + spacing;
    if (m_checkable) content += ScenePaint::dp(14) + spacing;
    if (m_hasSubmenu) content += ScenePaint::dp(16) + spacing;
    setImplicitSize(content + 2 * ScenePaint::dp(kSideMargin), ScenePaint::dp(touchSheet ? 48 : 34));
    update();
}

MenuRowItem::Parts MenuRowItem::layoutParts() const {
    Parts parts;
    const int spacing = ScenePaint::dp(kSpacing);
    const auto box = [this](qreal left, qreal boxWidth, qreal boxHeight) {
        return QRectF(left, qRound((height() - boxHeight) / 2.0), boxWidth, boxHeight);
    };
    qreal left = ScenePaint::dp(kSideMargin);
    qreal right = width() - ScenePaint::dp(kSideMargin);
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

qreal MenuRowItem::hoverOpacity() const {
    const qreal target = m_hovered ? 1.0 : 0.0;
    if (!m_fadeTimer.isActive()) return target;
    return m_fadeFrom + (target - m_fadeFrom) * qMin(1.0, m_fadeClock.elapsed() / qreal(kFadeMs));
}

void MenuRowItem::setHovered(bool hovered, bool animated) {
    if (m_hovered == hovered && (animated || !m_fadeTimer.isActive())) return;
    m_fadeFrom = hoverOpacity();
    m_hovered = hovered;
    if (animated) {
        m_fadeClock.start();
        m_fadeTimer.start(kFrameMs, this);
    } else {
        m_fadeTimer.stop();
    }
    update();
}

void MenuRowItem::hoverEnterEvent(QHoverEvent*) {
    setHovered(true, true);
}

void MenuRowItem::hoverLeaveEvent(QHoverEvent*) {
    setHovered(false, true);
}

void MenuRowItem::mousePressEvent(QMouseEvent*) {
    m_pressed = true;
}

void MenuRowItem::mouseReleaseEvent(QMouseEvent* event) {
    const bool clicked = m_pressed && contains(event->position());
    m_pressed = false;
    if (clicked) emit triggered();
}

void MenuRowItem::mouseUngrabEvent() {
    m_pressed = false;
}

void MenuRowItem::timerEvent(QTimerEvent* event) {
    if (event->timerId() != m_fadeTimer.timerId()) {
        QQuickItem::timerEvent(event);
        return;
    }
    if (m_fadeClock.elapsed() >= kFadeMs) m_fadeTimer.stop();
    update();
}

void MenuRowItem::geometryChange(const QRectF& newGeometry, const QRectF& oldGeometry) {
    QQuickItem::geometryChange(newGeometry, oldGeometry);
    if (newGeometry.size() == oldGeometry.size()) return;
    m_contentDirty = true;
    update();
}

void MenuRowItem::itemChange(ItemChange change, const ItemChangeData& value) {
    QQuickItem::itemChange(change, value);
    switch (change) {
    case ItemSceneChange:
        disconnect(m_windowWidth);
        if (value.window) m_windowWidth = connect(value.window, &QWindow::widthChanged, this, [this]() {
            if (InputActivity::s_instance && InputActivity::s_instance->touchActive()) refresh();
        });
        refresh();
        break;
    case ItemDevicePixelRatioHasChanged:
        m_contentDirty = true;
        update();
        break;
    case ItemVisibleHasChanged:
    case ItemEnabledHasChanged:
        if (!value.boolValue) setHovered(false, false);
        break;
    default:
        break;
    }
}

QSGNode* MenuRowItem::updatePaintNode(QSGNode* oldNode, UpdatePaintNodeData*) {
    const auto* theme = ThemeManager::s_instance;
    if (width() <= 0.0 || height() <= 0.0 || !window() || !theme) {
        delete oldNode;
        m_contentDirty = true;
        return nullptr;
    }
    auto* root = static_cast<MenuRowNode*>(oldNode);
    if (!root) {
        root = new MenuRowNode;
        m_contentDirty = true;
    }
    const qreal dpr = ScenePaint::pixelRatio(this);
    const qreal opacity = hoverOpacity();
    if (root->hover && (m_contentDirty || opacity <= 0.0)) {
        root->removeChildNode(root->hover);
        delete root->hover;
        root->hover = nullptr;
    }
    if (!root->hover && opacity > 0.0) {
        root->hover = new QSGOpacityNode;
        ScenePaint::addBox(root->hover, window(), boundingRect(),
                           {.fill = theme->hoverColor(), .radius = qreal(ScenePaint::dp(6))}, dpr);
        root->prependChildNode(root->hover);
    }
    if (root->hover) root->hover->setOpacity(opacity);
    if (!m_contentDirty) return root;
    m_contentDirty = false;

    if (root->content) {
        root->removeChildNode(root->content);
        delete root->content;
    }
    root->content = new QSGNode;
    const Parts parts = layoutParts();
    const QColor muted = theme->secondaryTextColor();
    if (!parts.dot.isEmpty()) {
        const QSizeF dot(ScenePaint::dp(12), ScenePaint::dp(12));
        ScenePaint::addBox(root->content, window(), QRectF(ScenePaint::centered(parts.dot, dot), dot),
                           {.fill = m_dotColor, .radius = dot.width() / 2.0, .border = theme->borderColor(),
                            .borderWidth = m_dotColor.alpha() == 0 ? 1.0 : 0.0}, dpr);
    }
    if (!parts.icon.isEmpty()) {
        ScenePaint::addIcon(root->content, window(), m_icon, m_danger ? theme->badgeColor() : theme->iconColor(), parts.icon, dpr);
    }
    if (!m_label.isEmpty() && parts.label.width() > 0.0) {
        ScenePaint::addText(root->content, window(), ScenePaint::TextLine(m_label, labelFont(), parts.label.width()),
                            parts.label.topLeft(), m_danger ? theme->badgeColor() : theme->textColor());
    }
    if (!parts.shortcut.isEmpty()) {
        ScenePaint::addText(root->content, window(), ScenePaint::TextLine(m_shortcut, shortcutFont()), parts.shortcut.topLeft(), muted);
    }
    if (m_checked && !parts.check.isEmpty()) {
        ScenePaint::addIcon(root->content, window(), QStringLiteral("check"), theme->uiLinkColor(), parts.check, dpr);
    }
    if (!parts.arrow.isEmpty()) {
        ScenePaint::addIcon(root->content, window(), QStringLiteral("chevron_right_small"), muted, parts.arrow, dpr);
    }
    root->appendChildNode(root->content);
    return root;
}

}

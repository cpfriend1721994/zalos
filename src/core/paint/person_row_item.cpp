#include "person_row_item.h"

#include "avatar_item.h"
#include "scene_paint.h"
#include "platform/theme_manager.h"
#include "toggle_item.h"

#include <QCursor>
#include <QHoverEvent>
#include <QMouseEvent>
#include <QSGNode>

#include <utility>

namespace Zalos::Core::Paint {

using Platform::ThemeManager;

namespace {

constexpr int kCheckSlot = 24;
constexpr int kCheckInset = 4;
constexpr int kCheckBox = 16;
constexpr int kNoteGap = 5;

}

PersonRowItem::PersonRowItem(QQuickItem* parent) : PressableItem(parent) {}

QFont PersonRowItem::titleFont() const {
    return ScenePaint::uiFont(m_titlePixelSize > 0 ? m_titlePixelSize : ScenePaint::textPx(TextRole::Body), m_titleBold ? QFont::DemiBold : QFont::Normal);
}

QFont PersonRowItem::noteFont() const {
    return ScenePaint::uiFont(m_notePixelSize > 0 ? m_notePixelSize : ScenePaint::textPx(TextRole::Caption));
}

void PersonRowItem::setInteractive(bool interactive) {
    if (m_interactive == interactive) return;
    m_interactive = interactive;
    setCursor(interactive ? Qt::PointingHandCursor : Qt::ArrowCursor);
    stateChanged();
    emit interactiveChanged();
}

void PersonRowItem::setPassive(bool passive) {
    if (m_passive == passive) return;
    m_passive = passive;
    if (passive) setInert();
    emit passiveChanged();
}

void PersonRowItem::setHasContextMenu(bool enabled) {
    if (m_contextMenu == enabled) return;
    m_contextMenu = enabled;
    setAcceptedMouseButtons(enabled ? Qt::LeftButton | Qt::RightButton : Qt::LeftButton);
    emit hasContextMenuChanged();
}

void PersonRowItem::setHighlighted(bool highlighted) {
    if (m_highlighted == highlighted) return;
    m_highlighted = highlighted;
    stateChanged();
    emit highlightedChanged();
}

void PersonRowItem::setSelectedFill(bool selected) {
    if (!assignPaint(m_selectedFill, selected, &PersonRowItem::selectedFillChanged)) return;
    stateChanged();
}

void PersonRowItem::setAvatarHovered(bool hovered) {
    if (m_avatarHovered == hovered) return;
    m_avatarHovered = hovered;
    emit avatarHoveredChanged();
}

void PersonRowItem::measure() {
    Parts parts;
    qreal x = m_leftInset;
    const qreal side = ScenePaint::dp(m_avatarSize);
    const auto middle = [this](qreal partHeight) { return ScenePaint::centered(boundingRect(), QSizeF(0.0, partHeight)).y(); };
    if (m_checkable) {
        const qreal box = ScenePaint::dp(kCheckBox);
        parts.check = QRectF(x + ScenePaint::dp(kCheckInset), middle(box), box, box);
        x += ScenePaint::dp(kCheckSlot) + m_itemSpacing;
    }
    parts.avatar = QRectF(x, middle(side), side, side);
    if (side > 0.0) x += side + m_itemSpacing;
    qreal right = width() - m_rightInset - (m_trailingWidth > 0.0 ? m_trailingWidth + m_itemSpacing : 0.0);

    const qreal titleHeight = ScenePaint::lineHeight(titleFont());
    qreal textHeight = titleHeight;
    if (m_detail.isEmpty()) {
        m_detailBlock.clear();
    } else {
        m_detailBlock.setPlain(m_detail, ScenePaint::uiFont(m_detailPixelSize > 0 ? m_detailPixelSize : ScenePaint::textPx(TextRole::Caption)), m_detailLines);
        m_detailBlock.fit(qMax(1.0, right - x));
        textHeight += m_lineSpacing + m_detailBlock.height();
    }
    const qreal top = m_detail.isEmpty() ? middle(textHeight) : qRound((height() - textHeight) / 2.0);
    if (!m_note.isEmpty()) {
        const ScenePaint::TextLine note(m_note, noteFont());
        parts.note = QRectF(right - note.width(), top + qRound((titleHeight - note.height()) / 2.0), note.width(), note.height());
    }
    if (!m_detail.isEmpty()) parts.detail = QRectF(x, top + titleHeight + m_lineSpacing, qMax(0.0, right - x), m_detailBlock.height());
    if (!m_note.isEmpty()) right = parts.note.left() - kNoteGap;
    parts.title = QRectF(x, top, qMax(0.0, right - x), titleHeight);
    parts.contentHeight = qMax(side, textHeight);

    const bool grown = !qFuzzyCompare(1.0 + parts.contentHeight, 1.0 + m_parts.contentHeight);
    m_parts = parts;
    placeAvatar();
    if (grown) emit contentHeightChanged();
}

void PersonRowItem::placeAvatar() {
    if (m_avatarSize <= 0) {
        if (m_avatar) m_avatar->setVisible(false);
        return;
    }
    if (!m_avatar) {
        m_avatar = new AvatarItem(this);
        m_avatar->setObjectName(QStringLiteral("personAvatar"));
    }
    m_avatar->setVisible(true);
    m_avatar->setAvatarSize(m_avatarSize);
    m_avatar->setIconName(m_avatarIcon);
    m_avatar->setName(m_personName);
    m_avatar->setColorKey(m_colorKey);
    m_avatar->setIsOnline(m_online);
    m_avatar->setShowStatusDot(m_statusDot);
    m_avatar->setPeople(m_avatarUrl, m_group, m_memberCount, m_memberAvatars);
    m_avatar->setPosition(m_parts.avatar.topLeft());
}

void PersonRowItem::stateChanged() {
    const bool lit = !m_selectedFill && (m_highlighted || (hovered() && m_interactive));
    run(m_tint, lit ? 1.0 : 0.0, m_reusing ? 0 : m_fadeDuration);
    if (!hovered()) setAvatarHovered(false);
    updateOverlay(m_tint.value() > 0.0);
}

void PersonRowItem::frame() {
    updateOverlay(m_tint.value() > 0.0);
}

void PersonRowItem::hoverMoveEvent(QHoverEvent* event) {
    setAvatarHovered(m_avatarOpens && m_parts.avatar.contains(event->position()));
    event->ignore();
}

void PersonRowItem::mousePressEvent(QMouseEvent* event) {
    m_avatarPressed = m_avatarOpens && m_parts.avatar.contains(event->position());
    PressableItem::mousePressEvent(event);
}

void PersonRowItem::mouseReleaseEvent(QMouseEvent* event) {
    if (event->button() != Qt::RightButton) {
        PressableItem::mouseReleaseEvent(event);
        return;
    }
    const bool inside = pressed() && contains(event->position());
    mouseUngrabEvent();
    m_avatarPressed = false;
    if (inside) emit contextRequested(event->position().x(), event->position().y());
}

void PersonRowItem::activate() {
    if (std::exchange(m_avatarPressed, false)) emit avatarClicked();
    else emit clicked();
}

void PersonRowItem::paintBack(QSGNode* parent, qreal dpr) const {
    const auto* theme = ThemeManager::s_instance;
    if (theme) {
        if (m_selectedFill) ScenePaint::addBox(parent, window(), boundingRect(), {.fill = theme->selectedColor(), .radius = m_radius}, dpr);
        if (drawsFill()) ScenePaint::addFadedBox(parent, window(), boundingRect(), {.fill = m_fillColor, .radius = m_radius}, dpr, 1.0 - m_tint.value());
        const bool lit = m_tint.value() > 0.0;
        noteOverlay(lit);
        if (lit) ScenePaint::addFadedBox(parent, window(), boundingRect(), {.fill = theme->hoverColor(), .radius = m_radius}, dpr, m_tint.value());
    }
    if (m_checkable && m_radio) {
        const qreal slot = ScenePaint::dp(kCheckSlot);
        const QRectF area(ScenePaint::centered(m_parts.check, QSizeF(slot, slot)), QSizeF(slot, slot));
        ToggleItem::paintRing(parent, window(), area, {.checked = m_checked}, dpr);
    } else if (m_checkable) {
        ToggleItem::paintCheck(parent, window(), m_parts.check,
                               {.checked = m_checked, .enabled = m_checkEnabled, .round = true}, dpr);
    }
}

void PersonRowItem::patchBack(QSGNode* back) const {
    bool idle = drawsFill();
    for (QSGNode* child = back->firstChild(); child; child = child->nextSibling()) {
        if (child->type() != QSGNode::OpacityNodeType) continue;
        static_cast<QSGOpacityNode*>(child)->setOpacity(idle ? 1.0 - m_tint.value() : m_tint.value());
        if (!idle) return;
        idle = false;
    }
}

QColor PersonRowItem::resolvedTitleColor() const {
    const auto* theme = ThemeManager::s_instance;
    if (m_titleColor.isValid() && m_titleColor.alpha() > 0) return m_titleColor;
    if (theme && m_identityTitleColor) {
        const QString& key = m_colorKey.isEmpty() ? m_personName : m_colorKey;
        if (!key.isEmpty()) return theme->senderNameColor(key);
    }
    return theme ? theme->textColor() : QColor();
}

void PersonRowItem::paintFront(QSGNode* parent, qreal) const {
    const auto* theme = ThemeManager::s_instance;
    if (!m_title.isEmpty() && m_parts.title.width() > 0.0) {
        ScenePaint::addText(parent, window(), ScenePaint::TextLine(m_title, titleFont(), m_parts.title.width()), m_parts.title.topLeft(),
                            resolvedTitleColor());
    }
    if (!m_note.isEmpty()) {
        ScenePaint::addText(parent, window(), ScenePaint::TextLine(m_note, noteFont()), m_parts.note.topLeft(), theme->mutedTextColor());
    }
    if (!m_detail.isEmpty()) {
        const QColor ink = m_detailColor.isValid() ? m_detailColor : theme->secondaryTextColor();
        m_detailBlock.paint(parent, window(), m_parts.detail.topLeft(), ink, ink);
    }
}

}

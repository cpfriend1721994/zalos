#include "person_row_item.h"

#include "avatar_item.h"
#include "scene_paint.h"
#include "platform/theme_manager.h"
#include "toggle_item.h"

#include <QCursor>
#include <QHoverEvent>
#include <QMouseEvent>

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
    return ScenePaint::uiFont(m_titlePixelSize > 0 ? m_titlePixelSize : ScenePaint::fontPx(13, 10), m_titleBold ? QFont::DemiBold : QFont::Normal);
}

QFont PersonRowItem::noteFont() const {
    return ScenePaint::uiFont(ScenePaint::fontPx(11, 8));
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

void PersonRowItem::setHighlighted(bool highlighted) {
    if (m_highlighted == highlighted) return;
    m_highlighted = highlighted;
    stateChanged();
    emit highlightedChanged();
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
    x += side + m_itemSpacing;
    qreal right = width() - m_rightInset - (m_trailingWidth > 0.0 ? m_trailingWidth + m_itemSpacing : 0.0);

    const qreal titleHeight = ScenePaint::TextLine(QStringLiteral(" "), titleFont()).height();
    qreal textHeight = titleHeight;
    if (m_detail.isEmpty()) {
        m_detailBlock.clear();
    } else {
        m_detailBlock.setPlain(m_detail, ScenePaint::uiFont(m_detailPixelSize > 0 ? m_detailPixelSize : ScenePaint::fontPx(12, 9)), m_detailLines);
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
    if (!m_avatar) {
        m_avatar = new AvatarItem(this);
        m_avatar->setObjectName(QStringLiteral("personAvatar"));
    }
    m_avatar->setAvatarSize(m_avatarSize);
    m_avatar->setName(m_personName);
    m_avatar->setIsGroup(m_group);
    m_avatar->setMemberCount(m_memberCount);
    m_avatar->setMemberAvatars(m_memberAvatars);
    m_avatar->setIsOnline(m_online);
    m_avatar->setShowStatusDot(m_statusDot);
    m_avatar->setAvatarUrl(m_avatarUrl);
    m_avatar->setPosition(m_parts.avatar.topLeft());
}

void PersonRowItem::stateChanged() {
    const bool lit = m_highlighted || (hovered() && m_interactive);
    run(m_tint, lit ? 1.0 : 0.0, m_reusing ? 0 : m_fadeDuration);
    if (!hovered()) setAvatarHovered(false);
    repaintBack();
}

void PersonRowItem::hoverMoveEvent(QHoverEvent* event) {
    setAvatarHovered(m_avatarOpens && m_parts.avatar.contains(event->position()));
    event->ignore();
}

void PersonRowItem::mousePressEvent(QMouseEvent* event) {
    m_avatarPressed = m_avatarOpens && m_parts.avatar.contains(event->position());
    PressableItem::mousePressEvent(event);
}

void PersonRowItem::activate() {
    if (std::exchange(m_avatarPressed, false)) emit avatarClicked();
    else emit clicked();
}

void PersonRowItem::paintBack(QSGNode* parent, qreal dpr) const {
    const auto* theme = ThemeManager::s_instance;
    const qreal tint = m_tint.value();
    if (tint > 0.0) {
        ScenePaint::addBox(parent, window(), boundingRect(),
                           {.fill = ScenePaint::blend(theme->hoverClearColor(), theme->hoverColor(), tint), .radius = m_radius}, dpr);
    }
    if (m_checkable) {
        ToggleItem::paintCheck(parent, window(), m_parts.check,
                               {.checked = m_checked, .enabled = m_checkEnabled, .round = true}, dpr);
    }
}

void PersonRowItem::paintFront(QSGNode* parent, qreal) const {
    const auto* theme = ThemeManager::s_instance;
    if (!m_title.isEmpty() && m_parts.title.width() > 0.0) {
        ScenePaint::addText(parent, window(), ScenePaint::TextLine(m_title, titleFont(), m_parts.title.width()), m_parts.title.topLeft(),
                            m_titleColor.isValid() ? m_titleColor : theme->textColor());
    }
    if (!m_note.isEmpty()) {
        ScenePaint::addText(parent, window(), ScenePaint::TextLine(m_note, noteFont()), m_parts.note.topLeft(), theme->secondaryTextColor());
    }
    if (!m_detail.isEmpty()) {
        const QColor ink = m_detailColor.isValid() ? m_detailColor : theme->secondaryTextColor();
        m_detailBlock.paint(parent, window(), m_parts.detail.topLeft(), ink, ink);
    }
}

}

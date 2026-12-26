#include "settings_row_item.h"

#include "scene_paint.h"
#include "platform/theme_manager.h"

#include <QtMath>

#include <utility>

namespace Zalos::Core::Paint {

using Platform::ThemeManager;

namespace {

constexpr int kLeft = 16;
constexpr int kRight = 12;
constexpr int kGap = 12;
constexpr int kLineGap = 2;
constexpr int kControlHeight = 24;
constexpr int kCardRadius = 10;
constexpr int kMinimumText = 150;
constexpr int kBadge = 36;
constexpr int kBadgeIcon = 18;

}

SettingsRowItem::SettingsRowItem(QQuickItem* parent) : PressableItem(parent) {
    setInert();
}

QRectF SettingsRowItem::badgeRect() const {
    const qreal side = ScenePaint::dp(kBadge);
    return {qreal(ScenePaint::dp(kLeft)), ScenePaint::centered(m_head, QSizeF(0.0, side)).y(), side, side};
}

qreal SettingsRowItem::textHeight() const {
    return m_heading.height() + (m_subtitle.isEmpty() ? 0.0 : ScenePaint::dp(kLineGap) + m_details.height());
}

qreal SettingsRowItem::textLeft() const {
    return ScenePaint::dp(kLeft) + (m_iconName.isEmpty() ? 0 : ScenePaint::dp(kBadge) + ScenePaint::dp(kGap));
}

void SettingsRowItem::measure() {
    const bool strong = !m_subtitle.isEmpty() && !m_grouped;
    const qreal gap = ScenePaint::dp(kGap);
    const qreal minimumText = ScenePaint::dp(kMinimumText);
    const qreal line = width() - textLeft() - ScenePaint::dp(kRight);
    const qreal room = width() > 0.0 ? line - gap - m_trailingWidth : minimumText;
    const bool below = m_trailingHeight > 0.0 && room < minimumText;
    const qreal textWidth = qMax<qreal>(1.0, below ? line : room);
    m_heading.setPlain(m_title, ScenePaint::uiFont(ScenePaint::fontPx(13, 10), strong ? QFont::DemiBold : QFont::Normal), m_singleLine ? 1 : 0);
    m_heading.fit(textWidth);
    if (m_subtitle.isEmpty()) {
        m_details.clear();
    } else {
        m_details.setPlain(m_subtitle, ScenePaint::uiFont(ScenePaint::fontPx(11, 8)));
        m_details.fit(textWidth);
    }
    const qreal head = qMax<qreal>(textHeight(), m_iconName.isEmpty() ? 0 : ScenePaint::dp(kBadge));
    const qreal headHeight = below ? qCeil(head) : head;
    const qreal content = below ? headHeight + gap + m_trailingHeight
                                : qMax(qMax(headHeight, m_trailingHeight), qreal(ScenePaint::dp(kControlHeight)));
    setImplicitHeight(m_grouped ? qMax<qreal>(ScenePaint::dp(42), content + ScenePaint::dp(16))
                                : qMax<qreal>(ScenePaint::dp(48), content + ScenePaint::dp(20)));
    const QRectF area = boundingRect();
    if (below) {
        m_head = QRectF(0.0, ScenePaint::centered(area, QSizeF(0.0, content)).y(), width(), headHeight);
        placeTrailing(QPointF(ScenePaint::dp(kLeft), m_head.bottom() + gap));
    } else {
        m_head = area;
        placeTrailing(QPointF(width() - ScenePaint::dp(kRight) - m_trailingWidth,
                              ScenePaint::centered(area, QSizeF(0.0, m_trailingHeight)).y()));
    }
}

void SettingsRowItem::placeTrailing(const QPointF& position) {
    const QPointF previous = std::exchange(m_trailing, position);
    if (previous.x() != position.x()) emit trailingXChanged();
    if (previous.y() != position.y()) emit trailingYChanged();
}

void SettingsRowItem::geometryChange(const QRectF& newGeometry, const QRectF& oldGeometry) {
    PressableItem::geometryChange(newGeometry, oldGeometry);
    if ((newGeometry.y() > 0.0) != (oldGeometry.y() > 0.0)) repaintBack();
}

void SettingsRowItem::paintBack(QSGNode* parent, qreal dpr) const {
    const auto* theme = ThemeManager::s_instance;
    if (!m_grouped) {
        ScenePaint::addBox(parent, window(), boundingRect(), {.fill = theme->cardBackgroundColor(), .radius = qreal(ScenePaint::dp(kCardRadius))}, dpr);
    } else if (y() > 0.0) {
        const qreal length = width() - ScenePaint::dp(28);
        if (length > 0.0) ScenePaint::addBox(parent, window(), QRectF(ScenePaint::dp(kLeft), 0.0, length, 1.0), {.fill = theme->dividerColor()}, dpr);
    }
    if (m_iconName.isEmpty()) return;
    const QRectF badge = badgeRect();
    ScenePaint::addBox(parent, window(), badge, {.fill = theme->accentTonalColor(), .radius = badge.width() / 2.0}, dpr);
}

void SettingsRowItem::paintFront(QSGNode* parent, qreal dpr) const {
    const auto* theme = ThemeManager::s_instance;
    if (!m_iconName.isEmpty()) {
        const QSizeF size(ScenePaint::dp(kBadgeIcon), ScenePaint::dp(kBadgeIcon));
        ScenePaint::addIcon(parent, window(), m_iconName, theme->accentTonalTextColor(), QRectF(ScenePaint::centered(badgeRect(), size), size), dpr);
    }
    const qreal left = textLeft();
    const qreal top = ScenePaint::centered(m_head, QSizeF(0.0, textHeight())).y();
    m_heading.paint(parent, window(), QPointF(left, top), theme->textColor(), theme->uiLinkColor());
    if (m_subtitle.isEmpty()) return;
    m_details.paint(parent, window(), QPointF(left, top + m_heading.height() + ScenePaint::dp(kLineGap)), theme->secondaryTextColor(), theme->uiLinkColor());
}

}

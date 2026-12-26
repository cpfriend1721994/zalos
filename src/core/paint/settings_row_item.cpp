#include "settings_row_item.h"

#include "scene_paint.h"
#include "platform/theme_manager.h"

namespace Zalos::Core::Paint {

using Platform::ThemeManager;

namespace {

constexpr int kLeft = 16;
constexpr int kRight = 12;
constexpr int kGap = 12;
constexpr int kLineGap = 2;
constexpr int kControlHeight = 24;
constexpr int kCardRadius = 10;

}

SettingsRowItem::SettingsRowItem(QQuickItem* parent) : PressableItem(parent) {
    setInert();
}

qreal SettingsRowItem::textHeight() const {
    return m_heading.height() + (m_subtitle.isEmpty() ? 0.0 : ScenePaint::dp(kLineGap) + m_details.height());
}

void SettingsRowItem::measure() {
    const bool strong = !m_subtitle.isEmpty() && !m_grouped;
    const qreal room = qMax(1.0, width() - ScenePaint::dp(kLeft) - ScenePaint::dp(kRight) - ScenePaint::dp(kGap) - m_trailingWidth);
    m_heading.setPlain(m_title, ScenePaint::uiFont(ScenePaint::fontPx(13, 10), strong ? QFont::DemiBold : QFont::Normal), m_singleLine ? 1 : 0);
    m_heading.fit(room);
    if (m_subtitle.isEmpty()) {
        m_details.clear();
    } else {
        m_details.setPlain(m_subtitle, ScenePaint::uiFont(ScenePaint::fontPx(11, 8)));
        m_details.fit(room);
    }
    const qreal content = qMax<qreal>(textHeight(), ScenePaint::dp(kControlHeight));
    setImplicitHeight(m_grouped ? qMax<qreal>(ScenePaint::dp(42), content + ScenePaint::dp(16))
                                : qMax<qreal>(ScenePaint::dp(48), content + ScenePaint::dp(20)));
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
}

void SettingsRowItem::paintFront(QSGNode* parent, qreal) const {
    const auto* theme = ThemeManager::s_instance;
    const qreal left = ScenePaint::dp(kLeft);
    const qreal top = ScenePaint::centered(boundingRect(), QSizeF(0.0, textHeight())).y();
    m_heading.paint(parent, window(), QPointF(left, top), theme->textColor(), theme->uiLinkColor());
    if (m_subtitle.isEmpty()) return;
    m_details.paint(parent, window(), QPointF(left, top + m_heading.height() + ScenePaint::dp(kLineGap)), theme->secondaryTextColor(), theme->uiLinkColor());
}

}

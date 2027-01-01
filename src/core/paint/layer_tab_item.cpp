#include "layer_tab_item.h"

#include "scene_paint.h"
#include "platform/theme_manager.h"

#include <QtMath>

namespace Zalos::Core::Paint {

using Platform::ThemeManager;

namespace {

constexpr int kLayerTabHeight = 36;
constexpr int kLayerTabSpacing = 4;
constexpr int kLayerTabBadgeMin = 16;
constexpr int kLayerTabBadgeHeight = 15;
constexpr int kLayerTabBadgePad = 8;
constexpr int kLayerTabDividerGap = 8;
constexpr int kLayerTabDividerHeight = 12;
constexpr float kLayerTabDividerOpacity = 0.85f;
constexpr qreal kLayerTabUnderline = 2.0;

QFont layerTabBadgeFont() {
    return ScenePaint::textFont(TextRole::Badge, QFont::DemiBold);
}

}

LayerTabItem::LayerTabItem(QQuickItem* parent) : PressableItem(parent) {}

QFont LayerTabItem::titleFont() const {
    return ScenePaint::uiFont(m_fontPx > 0 ? m_fontPx : ScenePaint::textPx(TextRole::Compact), m_selected ? QFont::DemiBold : QFont::Medium);
}

void LayerTabItem::measure() {
    const ScenePaint::TextLine title(m_title, titleFont());
    const qreal titleWidth = qCeil(title.width());
    const int tabHeight = ScenePaint::dp(kLayerTabHeight);
    const auto middle = [this](qreal size) { return qRound((height() - size) / 2.0); };
    qreal badgeWidth = 0.0;
    if (m_badgeCount > 0) {
        const ScenePaint::TextLine count(QString::number(m_badgeCount), layerTabBadgeFont());
        badgeWidth = qMax<qreal>(ScenePaint::dp(kLayerTabBadgeMin), qCeil(count.width()) + ScenePaint::dp(kLayerTabBadgePad));
    }
    const qreal total = titleWidth + (badgeWidth > 0.0 ? ScenePaint::dp(kLayerTabSpacing) + badgeWidth : 0.0);
    setImplicitSize(total, tabHeight);
    m_parts.title = QRectF(0.0, middle(title.height()), titleWidth, title.height());
    m_parts.badge = QRectF();
    if (badgeWidth > 0.0) {
        const int badgeHeight = ScenePaint::dp(kLayerTabBadgeHeight);
        m_parts.badge = QRectF(titleWidth + ScenePaint::dp(kLayerTabSpacing), middle(badgeHeight), badgeWidth, badgeHeight);
    }
    const int dividerHeight = ScenePaint::dp(kLayerTabDividerHeight);
    m_parts.divider = m_divided ? QRectF(-ScenePaint::dp(kLayerTabDividerGap) - 1, middle(dividerHeight), 1.0, dividerHeight) : QRectF();
    m_parts.underline = QRectF(0.0, height() - kLayerTabUnderline, width(), kLayerTabUnderline);
}

void LayerTabItem::paintFront(QSGNode* parent, qreal dpr) const {
    const auto* theme = ThemeManager::s_instance;
    if (!theme) return;
    const QColor accent = theme->uiLinkColor();
    ScenePaint::addText(parent, window(), ScenePaint::TextLine(m_title, titleFont()), m_parts.title.topLeft(),
                        m_selected ? accent : theme->secondaryTextColor());
    if (!m_parts.badge.isEmpty()) {
        ScenePaint::addBox(parent, window(), m_parts.badge, {.fill = theme->badgeColor(), .radius = m_parts.badge.height() / 2.0}, dpr);
        const ScenePaint::TextLine count(QString::number(m_badgeCount), layerTabBadgeFont());
        ScenePaint::addText(parent, window(), count, ScenePaint::centered(m_parts.badge, QSizeF(count.width(), count.height())), Qt::white);
    }
    QColor line = theme->borderColor();
    line.setAlphaF(line.alphaF() * kLayerTabDividerOpacity);
    ScenePaint::addFill(parent, window(), m_parts.divider, line);
    if (m_selected) ScenePaint::addFill(parent, window(), m_parts.underline, accent);
}

}

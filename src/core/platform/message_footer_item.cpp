#include "message_footer_item.h"

#include "scene_paint.h"
#include "theme_manager.h"

#include <QHoverEvent>
#include <QSGNode>

namespace Zalos::Core::Platform {

namespace {

constexpr int kSpacing = 6;
constexpr int kMaxSeenDiscs = 4;

QFont footerFont() {
    return ScenePaint::uiFont(ScenePaint::fontPx(12, 9));
}

}

MessageFooterItem::MessageFooterItem(QQuickItem* parent) : QQuickItem(parent) {
    setFlag(ItemHasContents, true);
    setAcceptHoverEvents(true);
    if (auto* theme = ThemeManager::s_instance) {
        connect(theme, &ThemeManager::uiScaleChanged, this, &MessageFooterItem::relayout);
        connect(theme, &ThemeManager::systemFontFamilyChanged, this, &MessageFooterItem::relayout);
        connect(theme, &ThemeManager::themeColorsChanged, this, &QQuickItem::update);
    }
}

void MessageFooterItem::componentComplete() {
    QQuickItem::componentComplete();
    relayout();
}

void MessageFooterItem::relayout() {
    if (!isComponentComplete()) return;
    qreal right = 0.0;
    qreal tallest = 0.0;
    bool placed = false;
    const auto place = [&](qreal partWidth, qreal partHeight) {
        const qreal left = placed ? right + kSpacing : 0.0;
        placed = true;
        right = left + partWidth;
        tallest = qMax(tallest, partHeight);
        return left;
    };
    m_timeWidth = 0.0;
    if (!m_timeText.isEmpty()) {
        const ScenePaint::TextLine line(m_timeText, footerFont());
        m_timeWidth = line.width();
        place(line.width(), line.height());
    }
    if (m_seenSlot) {
        const int discs = qMin(kMaxSeenDiscs, m_seenCount) + (m_seenCount > kMaxSeenDiscs ? 1 : 0);
        const int side = ScenePaint::dp(16);
        m_seenX = place(discs > 0 ? discs * side - (discs - 1) * ScenePaint::dp(6) : 0, side);
    }
    if (!m_statusText.isEmpty()) {
        const ScenePaint::TextLine line(m_statusText, footerFont());
        m_statusX = place(line.width(), line.height());
    }
    setImplicitSize(right, tallest);
    emit layoutChanged();
    update();
}

void MessageFooterItem::setTimeHovered(bool hovered) {
    if (m_timeHovered == hovered) return;
    m_timeHovered = hovered;
    emit timeHoveredChanged();
}

void MessageFooterItem::trackHover(QHoverEvent* event) {
    const bool overTime = event->position().x() < m_timeWidth;
    event->setAccepted(overTime);
    setTimeHovered(overTime);
}

void MessageFooterItem::hoverEnterEvent(QHoverEvent* event) {
    trackHover(event);
}

void MessageFooterItem::hoverMoveEvent(QHoverEvent* event) {
    trackHover(event);
}

void MessageFooterItem::hoverLeaveEvent(QHoverEvent*) {
    setTimeHovered(false);
}

void MessageFooterItem::geometryChange(const QRectF& newGeometry, const QRectF& oldGeometry) {
    QQuickItem::geometryChange(newGeometry, oldGeometry);
    if (newGeometry.size() != oldGeometry.size()) update();
}

void MessageFooterItem::itemChange(ItemChange change, const ItemChangeData& value) {
    QQuickItem::itemChange(change, value);
    if (change == ItemVisibleHasChanged && !value.boolValue) setTimeHovered(false);
    if (change == ItemDevicePixelRatioHasChanged || change == ItemSceneChange) update();
}

QSGNode* MessageFooterItem::updatePaintNode(QSGNode* oldNode, UpdatePaintNodeData*) {
    delete oldNode;
    const auto* theme = ThemeManager::s_instance;
    if (width() <= 0.0 || height() <= 0.0 || !window() || !theme) return nullptr;
    auto* root = new QSGNode;
    const auto draw = [&](const QString& text, qreal left, const QColor& color) {
        const ScenePaint::TextLine line(text, footerFont());
        ScenePaint::addText(root, window(), line, QPointF(left, qRound((height() - line.height()) / 2.0)), color);
    };
    if (!m_timeText.isEmpty()) draw(m_timeText, 0.0, theme->secondaryTextColor());
    if (m_statusDrawn && !m_statusText.isEmpty()) draw(m_statusText, m_statusX, m_statusColor);
    return root;
}

}

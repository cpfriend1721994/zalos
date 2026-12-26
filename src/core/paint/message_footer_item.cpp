#include "message_footer_item.h"

#include "scene_paint.h"
#include "platform/theme_manager.h"

#include <QHoverEvent>
#include <QSGNode>

namespace Zalos::Core::Paint {

using Platform::ThemeManager;

namespace {

constexpr int kSpacing = 6;
constexpr int kMaxSeenDiscs = 4;

QFont footerFont() {
    return ScenePaint::uiFont(ScenePaint::fontPx(12, 9));
}

}

MessageFooterItem::MessageFooterItem(QQuickItem* parent) : DrawnItem(parent) {
    setAcceptHoverEvents(true);
}

MessageFooterItem::Metrics MessageFooterItem::metricsOf(const Content& content) {
    Metrics metrics;
    bool placed = false;
    const auto place = [&](qreal partWidth, qreal partHeight) {
        const qreal left = placed ? metrics.size.width() + kSpacing : 0.0;
        placed = true;
        metrics.size = QSizeF(left + partWidth, qMax(metrics.size.height(), partHeight));
        return left;
    };
    metrics.size = QSizeF(0.0, 0.0);
    if (!content.timeText.isEmpty()) {
        const ScenePaint::TextLine line(content.timeText, footerFont());
        metrics.timeWidth = line.width();
        place(line.width(), line.height());
    }
    if (content.seenSlot) {
        const int discs = qMin(kMaxSeenDiscs, content.seenCount) + (content.seenCount > kMaxSeenDiscs ? 1 : 0);
        const int side = ScenePaint::dp(16);
        metrics.seenX = place(discs > 0 ? discs * side - (discs - 1) * ScenePaint::dp(6) : 0, side);
    }
    if (!content.statusText.isEmpty()) {
        const ScenePaint::TextLine line(content.statusText, footerFont());
        metrics.statusX = place(line.width(), line.height());
    }
    return metrics;
}

void MessageFooterItem::paint(QSGNode* parent, QQuickWindow* window, const Content& content, const Metrics& metrics, const QRectF& box) {
    const auto* theme = ThemeManager::s_instance;
    if (!theme) return;
    const auto draw = [&](const QString& text, qreal left, const QColor& color) {
        const ScenePaint::TextLine line(text, footerFont());
        ScenePaint::addText(parent, window, line, QPointF(box.x() + left, box.y() + qRound((box.height() - line.height()) / 2.0)), color);
    };
    if (!content.timeText.isEmpty()) draw(content.timeText, 0.0, theme->secondaryTextColor());
    if (content.statusDrawn && !content.statusText.isEmpty()) draw(content.statusText, metrics.statusX, content.statusColor);
}

void MessageFooterItem::measure() {
    m_metrics = metricsOf(m_content);
    setImplicitSize(m_metrics.size.width(), m_metrics.size.height());
    emit layoutChanged();
}

void MessageFooterItem::setTimeHovered(bool hovered) {
    if (m_timeHovered == hovered) return;
    m_timeHovered = hovered;
    emit timeHoveredChanged();
}

void MessageFooterItem::trackHover(QHoverEvent* event) {
    const bool overTime = event->position().x() < m_metrics.timeWidth;
    event->setAccepted(overTime);
    setTimeHovered(overTime);
}

void MessageFooterItem::hoverEnterEvent(QHoverEvent* event) {
    trackHover(event);
    event->ignore();
}

void MessageFooterItem::hoverMoveEvent(QHoverEvent* event) {
    trackHover(event);
    event->ignore();
}

void MessageFooterItem::hoverLeaveEvent(QHoverEvent* event) {
    setTimeHovered(false);
    event->ignore();
}

void MessageFooterItem::itemChange(ItemChange change, const ItemChangeData& value) {
    DrawnItem::itemChange(change, value);
    if (change == ItemVisibleHasChanged && !value.boolValue) setTimeHovered(false);
}

QSGNode* MessageFooterItem::updatePaintNode(QSGNode* oldNode, UpdatePaintNodeData*) {
    delete oldNode;
    if (width() <= 0.0 || height() <= 0.0 || !window()) return nullptr;
    auto* root = new QSGNode;
    paint(root, window(), m_content, m_metrics, boundingRect());
    return root;
}

}

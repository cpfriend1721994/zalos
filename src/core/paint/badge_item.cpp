#include "badge_item.h"

#include "scene_paint.h"
#include "platform/theme_manager.h"

#include <QSGNode>

#include <memory>

namespace Zalos::Core::Paint {

using Platform::ThemeManager;

BadgeItem::BadgeItem(QQuickItem* parent) : DrawnItem(parent) {
    BadgeItem::measure();
}

int BadgeItem::fontPixelSize() const {
    return m_fontPixelSize > 0 ? m_fontPixelSize : ScenePaint::textPx(TextRole::Caption);
}

QString BadgeItem::label(int count) {
    return count > 99 ? QStringLiteral("99+") : QString::number(count);
}

QSizeF BadgeItem::sizeFor(int count, qreal size, qreal sidePadding, const QFont& font) {
    const int height = ScenePaint::dp(int(size));
    const ScenePaint::TextLine line(label(count), font);
    return {qMax<qreal>(height, line.width() + ScenePaint::dp(int(sidePadding * 2.0))), qreal(height)};
}

void BadgeItem::paint(QSGNode* parent, QQuickWindow* window, const QRectF& rect, int count, const QFont& font, qreal dpr,
                      const QColor& border, qreal borderWidth) {
    const auto* theme = ThemeManager::s_instance;
    ScenePaint::addBox(parent, window, rect,
                       {.fill = theme ? theme->badgeColor() : QColor(Qt::red), .radius = rect.height() / 2.0,
                        .border = border, .borderWidth = borderWidth}, dpr);
    const ScenePaint::TextLine line(label(count), font);
    ScenePaint::addCenteredText(parent, window, line, rect, Qt::white);
}

QFont BadgeItem::labelFont() const {
    return ScenePaint::uiFont(fontPixelSize(), QFont::Weight(m_fontWeight));
}

void BadgeItem::measure() {
    const QSizeF size = sizeFor(m_count, m_size, m_sidePadding, labelFont());
    setImplicitSize(size.width(), size.height());
}

QSGNode* BadgeItem::updatePaintNode(QSGNode* oldNode, UpdatePaintNodeData*) {
    const std::unique_ptr<QSGNode> replaced(oldNode);
    if (m_count <= 0 || width() <= 0.0 || height() <= 0.0 || !window()) return nullptr;
    auto* root = new QSGNode;
    paint(root, window(), boundingRect(), m_count, labelFont(), ScenePaint::pixelRatio(this), m_borderColor, m_borderWidth);
    return root;
}

}

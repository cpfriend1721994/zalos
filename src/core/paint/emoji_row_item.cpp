#include "emoji_row_item.h"

#include "icon_image_provider.h"
#include "scene_paint.h"
#include "theme_manager.h"

#include <QCursor>
#include <QHoverEvent>
#include <QMouseEvent>
#include <QSGNode>

#include <memory>

namespace Zalos::Core::Paint {

using Platform::ThemeManager;

EmojiRowItem::EmojiRowItem(QQuickItem* parent) : DrawnItem(parent) {
    setFlag(ItemHasContents, true);
    setAcceptHoverEvents(true);
    setAcceptedMouseButtons(Qt::LeftButton);
}

int EmojiRowItem::cellCount() const {
    return int(qMax(m_glyphs.size(), qMax(m_icons.size(), m_inserts.size())));
}

int EmojiRowItem::colAt(const QPointF& pos) const {
    if (m_isHeader || m_cellSize <= 0.0) return -1;
    if (pos.y() < 0.0 || pos.y() >= height() || pos.x() < 0.0) return -1;
    const int col = int(pos.x() / m_cellSize);
    return (col >= 0 && col < cellCount()) ? col : -1;
}

void EmojiRowItem::setHoveredCol(int col) {
    if (m_hoveredCol == col) return;
    m_hoveredCol = col;
    if (m_hoveredCol >= 0) setCursor(Qt::PointingHandCursor);
    else unsetCursor();
    m_dirty = true;
    emit hoveredColChanged();
    update();
}

void EmojiRowItem::repaint() {
    m_dirty = true;
    update();
}

void EmojiRowItem::hoverEnterEvent(QHoverEvent* event) {
    setHoveredCol(colAt(event->position()));
    event->ignore();
}

void EmojiRowItem::hoverMoveEvent(QHoverEvent* event) {
    setHoveredCol(colAt(event->position()));
    event->ignore();
}

void EmojiRowItem::hoverLeaveEvent(QHoverEvent* event) {
    setHoveredCol(-1);
    event->ignore();
}

void EmojiRowItem::mousePressEvent(QMouseEvent* event) {
    m_pressedCol = colAt(event->position());
    event->setAccepted(m_pressedCol >= 0);
}

void EmojiRowItem::mouseDoubleClickEvent(QMouseEvent* event) {
    mousePressEvent(event);
}

void EmojiRowItem::mouseReleaseEvent(QMouseEvent* event) {
    const int pressed = m_pressedCol;
    m_pressedCol = -1;
    if (pressed >= 0 && pressed == colAt(event->position()) && pressed < m_inserts.size()) {
        emit picked(m_inserts.at(pressed));
    }
}

void EmojiRowItem::mouseUngrabEvent() {
    m_pressedCol = -1;
}

void EmojiRowItem::clearHover() {
    m_pressedCol = -1;
    setHoveredCol(-1);
}

void EmojiRowItem::itemChange(ItemChange change, const ItemChangeData& value) {
    if (change == ItemVisibleHasChanged && !value.boolValue) {
        clearHover();
    }
    DrawnItem::itemChange(change, value);
}

QSGNode* EmojiRowItem::updatePaintNode(QSGNode* oldNode, UpdatePaintNodeData*) {
    auto* root = static_cast<QSGNode*>(oldNode);
    if (!window() || !ThemeManager::s_instance || width() <= 0.0 || height() <= 0.0) {
        delete root;
        m_dirty = true;
        return nullptr;
    }
    if (!root || m_dirty) {
        const std::unique_ptr<QSGNode> replaced(root);
        root = new QSGNode;
        const auto* theme = ThemeManager::s_instance;
        const qreal dpr = ScenePaint::pixelRatio(this);
        if (m_isHeader) {
            if (!m_headerText.isEmpty()) {
                const QFont font = ScenePaint::uiFont(ScenePaint::fontPx(11, 9), QFont::DemiBold);
                const ScenePaint::TextLine line(m_headerText, font, width());
                const qreal y = qMax(0.0, height() - line.height() - 2.0);
                ScenePaint::addText(root, window(), line, QPointF(0.0, y), theme->secondaryTextColor());
            }
        } else {
            const int count = cellCount();
            const qreal cellW = m_cellSize;
            const qreal cellH = height();
            const QFont emojiFont = ScenePaint::uiFont(m_emojiPixelSize > 0 ? m_emojiPixelSize : ScenePaint::fontPx(22, 12));
            const int iconPx = qMax(12, m_emojiPixelSize > 0 ? m_emojiPixelSize : ScenePaint::fontPx(22, 12));
            for (int col = 0; col < count; ++col) {
                const QRectF cell(col * cellW, 0.0, cellW, cellH);
                if (col == m_hoveredCol || col == m_focusCol) {
                    ScenePaint::addBox(root, window(), cell, {.fill = theme->hoverColor(), .radius = qreal(ScenePaint::dp(8))}, dpr);
                }
                const QString icon = col < m_icons.size() ? m_icons.at(col) : QString();
                if (!icon.isEmpty()) {
                    const int pixels = qMax(1, qRound(iconPx * dpr));
                    const QSizeF box(iconPx, iconPx);
                    ScenePaint::addImage(root, window(),
                                         Platform::IconImageProvider::render(QStringLiteral("%1/%2").arg(icon).arg(iconPx), QSize(pixels, pixels)),
                                         QRectF(ScenePaint::centered(cell, box), box));
                } else if (col < m_glyphs.size() && !m_glyphs.at(col).isEmpty()) {
                    const ScenePaint::TextLine line(m_glyphs.at(col), emojiFont);
                    ScenePaint::addText(root, window(), line, ScenePaint::centered(cell, QSizeF(line.width(), line.height())),
                                        theme->textColor());
                }
            }
        }
        m_dirty = false;
    }
    return root;
}

}

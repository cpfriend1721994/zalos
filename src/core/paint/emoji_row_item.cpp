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

namespace {

struct EmojiRowNode : QSGNode {
    QSGNode* marks{nullptr};
};

}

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
    repaintMarks();
    emit hoveredColChanged();
}

void EmojiRowItem::setFocusCol(int value) {
    if (assignQuiet(m_focusCol, value, &EmojiRowItem::focusColChanged)) repaintMarks();
}

void EmojiRowItem::repaintMarks() {
    m_marksDirty = true;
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

void EmojiRowItem::paintHeader(QSGNode* parent) const {
    if (m_headerText.isEmpty()) return;
    const QFont font = ScenePaint::textFont(TextRole::Caption, QFont::DemiBold);
    const ScenePaint::TextLine line(m_headerText, font, width());
    const qreal y = qMax(0.0, height() - line.height() - 2.0);
    ScenePaint::addText(parent, window(), line, QPointF(0.0, y), ThemeManager::s_instance->secondaryTextColor());
}

void EmojiRowItem::paintMarks(QSGNode* parent) const {
    if (m_isHeader) return;
    const ScenePaint::BoxStyle style{.fill = ThemeManager::s_instance->hoverColor(), .radius = qreal(ScenePaint::dp(8))};
    const int count = cellCount();
    for (int col = 0; col < count; ++col) {
        if (col != m_hoveredCol && col != m_focusCol) continue;
        ScenePaint::addBox(parent, window(), QRectF(col * m_cellSize, 0.0, m_cellSize, height()), style, ScenePaint::pixelRatio(this));
    }
}

void EmojiRowItem::paintCells(QSGNode* parent) const {
    const int count = cellCount();
    const int fontPx = m_emojiPixelSize > 0 ? m_emojiPixelSize : ScenePaint::textPx(TextRole::EmojiPicker);
    const QFont emojiFont = ScenePaint::uiFont(fontPx);
    const int iconPx = qMax(12, fontPx);
    const int pixels = qMax(1, qRound(iconPx * ScenePaint::pixelRatio(this)));
    for (int col = 0; col < count; ++col) {
        const QRectF cell(col * m_cellSize, 0.0, m_cellSize, height());
        const QString icon = col < m_icons.size() ? m_icons.at(col) : QString();
        if (!icon.isEmpty()) {
            const QSizeF box(iconPx, iconPx);
            ScenePaint::addImage(parent, window(),
                                 Platform::IconImageProvider::render(QStringLiteral("%1/%2").arg(icon).arg(iconPx), QSize(pixels, pixels)),
                                 QRectF(ScenePaint::centered(cell, box), box));
        } else if (col < m_glyphs.size() && !m_glyphs.at(col).isEmpty()) {
            const ScenePaint::TextLine line(m_glyphs.at(col), emojiFont);
            ScenePaint::addCenteredText(parent, window(), line, cell, ThemeManager::s_instance->textColor());
        }
    }
}

QSGNode* EmojiRowItem::updatePaintNode(QSGNode* oldNode, UpdatePaintNodeData*) {
    auto* root = static_cast<EmojiRowNode*>(oldNode);
    if (!window() || !ThemeManager::s_instance || width() <= 0.0 || height() <= 0.0) {
        delete root;
        m_dirty = true;
        return nullptr;
    }
    std::unique_ptr<QSGNode> replaced;
    if (!root || m_dirty) {
        replaced.reset(root);
        root = new EmojiRowNode;
        root->marks = new QSGNode;
        root->appendChildNode(root->marks);
        if (m_isHeader) paintHeader(root);
        else paintCells(root);
        paintMarks(root->marks);
    } else if (m_marksDirty) {
        replaced.reset(root->marks);
        root->removeChildNode(root->marks);
        root->marks = new QSGNode;
        root->prependChildNode(root->marks);
        paintMarks(root->marks);
    }
    m_dirty = false;
    m_marksDirty = false;
    return root;
}

}

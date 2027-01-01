#include "tile_item.h"

#include "platform/theme_manager.h"
#include "scene_paint.h"

#include <QCursor>
#include <QSGNode>
#include <QtMath>

namespace Zalos::Core::Paint {

using Platform::ThemeManager;

namespace {

QColor either(const QColor& own, const QColor& fallback) { return own.isValid() ? own : fallback; }

}

TileItem::TileItem(QQuickItem* parent) : PressableItem(parent) {}

void TileItem::setAvailable(bool available) {
    if (!assignPaint(m_available, available, &TileItem::availableChanged)) return;
    setCursor(available ? Qt::PointingHandCursor : Qt::ForbiddenCursor);
}

void TileItem::activate() {
    if (m_available) PressableItem::activate();
}

QColor TileItem::fillNow() const {
    const auto* theme = ThemeManager::s_instance;
    if (!theme) return {};
    if (m_selected) return either(m_selectedColor, either(m_color, theme->selectedColor()));
    if (hot()) return either(m_hoverColor, either(m_color, theme->hoverColor()));
    return either(m_color, theme->hoverClearColor());
}

QColor TileItem::inkNow() const {
    const auto* theme = ThemeManager::s_instance;
    if (!theme) return {};
    const QColor rest = either(m_textColor, theme->textColor());
    if (m_selected) return either(m_selectedTextColor, rest);
    return hot() ? either(m_hoverTextColor, rest) : rest;
}

QColor TileItem::borderNow() const {
    const auto* theme = ThemeManager::s_instance;
    if (!theme) return {};
    const QColor rest = either(m_borderColor, theme->borderColor());
    return m_selected ? either(m_selectedBorderColor, rest) : rest;
}

qreal TileItem::borderWidthNow() const {
    return m_selected && m_selectedBorderWidth >= 0.0 ? m_selectedBorderWidth : m_borderWidth;
}

QFont TileItem::textFont(bool bold) const {
    const int pixels = m_fontPx > 0 ? m_fontPx : ScenePaint::textPx(TextRole::Body);
    QFont font = ScenePaint::uiFont(pixels, bold ? QFont::DemiBold : QFont::Weight(m_fontWeight));
    if (!m_fontFamily.isEmpty()) font.setFamily(m_fontFamily);
    return font;
}

QFont TileItem::detailFont() const {
    return ScenePaint::uiFont(textFont(false).pixelSize());
}

void TileItem::stateChanged() {
    if (!m_hoverTextColor.isValid() || (m_iconName.isEmpty() && m_text.isEmpty())) repaintBack();
    else repaint();
}

void TileItem::measure() {
    const qreal icon = m_iconName.isEmpty() ? 0.0 : ScenePaint::dp(m_iconSize);
    const qreal gap = icon > 0.0 && !m_text.isEmpty() ? m_itemSpacing : 0.0;
    qreal textWidth = 0.0;
    qreal textHeight = 0.0;
    if (!m_text.isEmpty()) {
        const ScenePaint::TextLine text(m_text, textFont(m_boldWhenSelected));
        textWidth = text.naturalWidth();
        textHeight = text.height();
    }
    qreal detailWidth = 0.0;
    qreal detailHeight = 0.0;
    if (!m_detail.isEmpty()) {
        const ScenePaint::TextLine detail(m_detail, detailFont());
        detailWidth = detail.naturalWidth();
        detailHeight = detail.height();
    }
    const qreal stack = textHeight + detailHeight;
    const qreal wanted = icon + gap + qMax(textWidth, detailWidth);
    setImplicitSize(qCeil(wanted + m_leftInset + m_rightInset), qCeil(qMax(icon, stack)));

    const qreal room = qMax(0.0, width() - m_leftInset - m_rightInset);
    const qreal used = qMin(wanted, room);
    const qreal start = m_leftInset + (m_leftAligned ? 0.0 : qRound((room - used) / 2.0));
    const qreal textRoom = qMax(0.0, room - icon - gap);
    const qreal top = qRound((height() - stack) / 2.0);
    m_parts.icon = icon > 0.0 ? QRectF(start, qRound((height() - icon) / 2.0), icon, icon) : QRectF();
    m_parts.text = m_text.isEmpty() ? QRectF() : QRectF(start + icon + gap, top, textRoom, textHeight);
    m_parts.detail = m_detail.isEmpty() ? QRectF() : QRectF(start + icon + gap, top + textHeight, textRoom, detailHeight);
}

void TileItem::paintBack(QSGNode* parent, qreal dpr) const {
    const QColor fill = fillNow();
    const qreal border = borderWidthNow();
    if (fill.alpha() == 0 && border <= 0.0) return;
    ScenePaint::addBox(parent, window(), boundingRect(),
                       {.fill = fill, .radius = m_radius, .border = border > 0.0 ? borderNow() : QColor(Qt::transparent), .borderWidth = border}, dpr);
}

void TileItem::paintFront(QSGNode* parent, qreal dpr) const {
    const auto* theme = ThemeManager::s_instance;
    const QColor ink = inkNow();
    if (!m_iconName.isEmpty()) ScenePaint::addIcon(parent, window(), m_iconName, either(m_iconColor, ink), m_parts.icon, dpr);
    if (!m_text.isEmpty() && m_parts.text.width() > 0.0) {
        const ScenePaint::TextLine line(m_text, textFont(m_boldWhenSelected && m_selected), m_parts.text.width(), m_elideMiddle ? Qt::ElideMiddle : Qt::ElideRight);
        ScenePaint::addText(parent, window(), line, m_parts.text.topLeft(), ink);
    }
    if (!m_detail.isEmpty() && m_parts.detail.width() > 0.0) {
        const ScenePaint::TextLine line(m_detail, detailFont(), m_parts.detail.width());
        ScenePaint::addText(parent, window(), line, m_parts.detail.topLeft(), theme->textColor());
    }
}

}

#include "text_pair_item.h"

#include "platform/theme_manager.h"
#include "scene_paint.h"

#include <QSGNode>
#include <QtMath>

namespace Zalos::Core::Paint {

using Platform::ThemeManager;

TextPairItem::TextPairItem(QQuickItem* parent) : DrawnItem(parent) {}

DrawnItem::Access TextPairItem::access() const {
    return {QAccessible::StaticText, m_detail.isEmpty() ? m_title : m_title + QStringLiteral(". ") + m_detail};
}

void TextPairItem::measure() {
    m_titleBlock.setPlain(m_title, ScenePaint::uiFont(m_titlePx > 0 ? m_titlePx : ScenePaint::textPx(TextRole::Body), QFont::Weight(m_titleWeight)), m_titleLines);
    m_detailBlock.setPlain(m_detail, ScenePaint::uiFont(m_detailPx > 0 ? m_detailPx : ScenePaint::textPx(TextRole::Caption), QFont::Weight(m_detailWeight)), m_detailLines);
    const qreal natural = qMax(m_titleBlock.naturalWidth(), m_detailBlock.naturalWidth());
    const qreal room = width() > 0.0 ? width() : natural;
    m_titleBlock.fit(room);
    m_detailBlock.fit(room);
    const qreal titleHeight = m_titleBlock.isEmpty() ? 0.0 : qCeil(m_titleBlock.height());
    const qreal detailHeight = m_detailBlock.isEmpty() ? 0.0 : qCeil(m_detailBlock.height());
    m_detailTop = titleHeight + (titleHeight > 0.0 && detailHeight > 0.0 ? m_spacing : 0.0);
    setImplicitSize(qCeil(natural), m_detailTop + detailHeight);
}

QSGNode* TextPairItem::updatePaintNode(QSGNode* oldNode, UpdatePaintNodeData*) {
    delete oldNode;
    const auto* theme = ThemeManager::s_instance;
    if (width() <= 0.0 || !window() || !theme) return nullptr;
    auto* root = new QSGNode;
    const QColor titleInk = m_titleColor.isValid() ? m_titleColor : theme->textColor();
    const QColor detailInk = m_detailColor.isValid() ? m_detailColor : theme->secondaryTextColor();
    if (!m_titleBlock.isEmpty()) m_titleBlock.paint(root, window(), QPointF(), titleInk, titleInk);
    if (!m_detailBlock.isEmpty()) m_detailBlock.paint(root, window(), QPointF(0.0, m_detailTop), detailInk, detailInk);
    return root;
}

}

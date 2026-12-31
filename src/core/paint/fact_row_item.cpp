#include "fact_row_item.h"

#include "platform/theme_manager.h"
#include "scene_paint.h"

#include <QFontMetricsF>
#include <QSGNode>
#include <QStringList>
#include <QtMath>

#include <utility>

namespace Zalos::Core::Paint {

using Platform::PersonFact;
using Platform::ThemeManager;

namespace {

constexpr int kFactGap = 6;
constexpr int kFactPad = 8;
constexpr int kFactRadius = 8;

QFont factValueFont() { return ScenePaint::uiFont(ScenePaint::fontPx(15, 12), QFont::DemiBold); }
QFont factLabelFont() { return ScenePaint::uiFont(ScenePaint::fontPx(11, 8)); }

qreal factLineHeight(const QFont& font) { return qCeil(QFontMetricsF(font).height()); }

void addFactText(QSGNode* parent, QQuickWindow* window, const QString& text, const QFont& font, const QRectF& area, const QColor& color) {
    const ScenePaint::TextLine line(text, font, area.width());
    ScenePaint::addText(parent, window, line, ScenePaint::centered(area, QSizeF(line.width(), line.height())), color);
}

}

FactRowItem::FactRowItem(QQuickItem* parent) : DrawnItem(parent) {}

void FactRowItem::measure() {
    const qreal text = factLineHeight(factValueFont()) + factLineHeight(factLabelFont());
    setImplicitHeight(m_facts.list.isEmpty() ? 0.0 : text + 2 * ScenePaint::dp(kFactPad));
}

DrawnItem::Access FactRowItem::access() const {
    QStringList parts;
    for (const PersonFact& fact : m_facts.list) parts.append(fact.value + QLatin1Char(' ') + fact.label);
    return {.role = QAccessible::StaticText, .name = parts.join(QStringLiteral(", "))};
}

QSGNode* FactRowItem::updatePaintNode(QSGNode* oldNode, UpdatePaintNodeData*) {
    delete oldNode;
    const auto* theme = ThemeManager::s_instance;
    const qsizetype count = m_facts.list.size();
    if (!theme || !window() || width() <= 0.0 || count == 0) return nullptr;
    auto* root = new QSGNode;
    const qreal gap = ScenePaint::dp(kFactGap);
    const qreal pad = ScenePaint::dp(kFactPad);
    const qreal side = (width() - gap * (count - 1)) / count;
    const qreal valueHeight = factLineHeight(factValueFont());
    const ScenePaint::BoxStyle style{.fill = theme->hoverColor(), .radius = qreal(ScenePaint::dp(kFactRadius))};
    qreal left = 0.0;
    for (const PersonFact& fact : std::as_const(m_facts.list)) {
        const QRectF tile(left, 0.0, side, height());
        ScenePaint::addBox(root, window(), tile, style, ScenePaint::pixelRatio(this));
        const QRectF value(left + pad / 2, pad, side - pad, valueHeight);
        const QRectF label(value.left(), value.bottom(), value.width(), factLineHeight(factLabelFont()));
        addFactText(root, window(), fact.value, factValueFont(), value, theme->textColor());
        addFactText(root, window(), fact.label, factLabelFont(), label, theme->secondaryTextColor());
        left += side + gap;
    }
    return root;
}

}

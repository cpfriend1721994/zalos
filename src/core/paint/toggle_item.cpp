#include "toggle_item.h"

#include "scene_paint.h"
#include "platform/theme_manager.h"

#include <QMatrix4x4>
#include <QSGNode>

namespace Zalos::Core::Paint {

using Platform::ThemeManager;

namespace {

constexpr int kMoveMs = 120;
constexpr int kSide = 24;
constexpr int kTrackWidth = 40;
constexpr int kTrackHeight = 20;
constexpr int kKnob = 16;
constexpr int kKnobInset = 2;
constexpr int kBox = 16;
constexpr int kBoxInset = 4;
constexpr int kLabelGap = 8;
constexpr int kRing = 18;
constexpr int kRingDot = 10;
constexpr qreal kThinRing = 1.5;

QFont labelFont() {
    return ScenePaint::uiFont(ScenePaint::fontPx(13, 10));
}

int labelLeft() {
    return ScenePaint::dp(kBoxInset) + ScenePaint::dp(kBox) + ScenePaint::dp(kLabelGap);
}

}

ToggleItem::ToggleItem(QQuickItem* parent, Kind kind) : PressableItem(parent), m_kind(kind) {
    setDisabledCursor(kind == Radio ? Qt::ArrowCursor : Qt::ForbiddenCursor);
    setActiveFocusOnTab(kind != Radio);
}

void ToggleItem::setChecked(bool checked) {
    if (m_checked == checked) return;
    m_checked = checked;
    const int duration = m_kind == Switch ? kMoveMs : 0;
    run(m_track, checked ? 1.0 : 0.0, duration);
    run(m_knob, checked ? 1.0 : 0.0, duration);
    if (m_kind == Switch) update();
    else repaintBack();
    syncAccess();
    emit checkedChanged();
}

void ToggleItem::frame() {
    if (m_kind == Switch) update();
    else repaintBack();
}

void ToggleItem::activate() {
    emit toggled(!m_checked);
    emit clicked();
}

void ToggleItem::measure() {
    if (m_kind == Switch) setOpacity(isEnabled() ? 1.0 : 0.9);
    const int side = ScenePaint::dp(kSide);
    if (m_kind != CheckBox || m_text.isEmpty()) {
        m_label.clear();
        setImplicitSize(m_kind == Switch ? ScenePaint::dp(kTrackWidth) : side, side);
        return;
    }
    m_label.setPlain(m_text, labelFont());
    const qreal wanted = side + ScenePaint::dp(kLabelGap) + m_label.naturalWidth();
    m_label.fit(qMax(1.0, (widthValid() ? width() : wanted) - labelLeft()));
    setImplicitSize(wanted, qMax<qreal>(side, m_label.height() + ScenePaint::dp(4)));
}

void ToggleItem::paintBack(QSGNode* parent, qreal dpr) const {
    if (m_kind == Switch) {
        paintSwitch(parent, dpr);
        return;
    }
    if (m_kind == Radio) {
        paintRing(parent, window(), boundingRect(), {.checked = m_checked, .hovered = hovered()}, dpr);
        return;
    }
    const int side = ScenePaint::dp(kBox);
    const QRectF box(ScenePaint::dp(kBoxInset), ScenePaint::centered(boundingRect(), QSizeF(side, side)).y(), side, side);
    paintCheck(parent, window(), box, {.checked = m_checked, .enabled = isEnabled(), .hovered = hovered(), .focused = hasActiveFocus(), .round = m_round}, dpr);
}

void ToggleItem::paintFront(QSGNode* parent, qreal) const {
    if (m_label.isEmpty()) return;
    const auto* theme = ThemeManager::s_instance;
    const qreal top = ScenePaint::centered(boundingRect(), QSizeF(0.0, m_label.height())).y();
    m_label.paint(parent, window(), QPointF(labelLeft(), top), isEnabled() ? theme->textColor() : theme->secondaryTextColor(), theme->uiLinkColor());
}

void ToggleItem::paintSwitch(QSGNode* parent, qreal dpr) const {
    const auto* theme = ThemeManager::s_instance;
    const QSizeF size(ScenePaint::dp(kTrackWidth), ScenePaint::dp(kTrackHeight));
    const QRectF track(QPointF(0.0, ScenePaint::centered(boundingRect(), size).y()), size);
    const QColor off = isEnabled() ? theme->inactiveSubtleColor() : theme->inactiveDisabledColor();
    const QColor on = isEnabled() ? theme->uiAccentColor() : theme->activeDisabledColor();
    const qreal trackRadius = track.height() / 2.0;
    ScenePaint::addBox(parent, window(), track, {.fill = off, .radius = trackRadius}, dpr);
    auto* fade = new QSGOpacityNode;
    fade->setOpacity(m_track.value());
    ScenePaint::addBox(fade, window(), track, {.fill = on, .radius = trackRadius}, dpr);
    parent->appendChildNode(fade);
    if (hasActiveFocus()) {
        ScenePaint::addBox(parent, window(), track,
                           {.fill = Qt::transparent, .radius = trackRadius, .border = theme->accentColor(), .borderWidth = 2.0}, dpr);
    }
    const qreal knob = ScenePaint::dp(kKnob);
    const qreal inset = ScenePaint::dp(kKnobInset);
    const qreal travel = track.width() - knob - 2.0 * inset;
    auto* slide = new QSGTransformNode;
    QMatrix4x4 matrix;
    matrix.translate(float(travel * m_knob.value()), 0.0F);
    slide->setMatrix(matrix);
    ScenePaint::addBox(slide, window(),
                       QRectF(track.x() + inset, track.y() + qRound((track.height() - knob) / 2.0), knob, knob),
                       {.fill = Qt::white, .radius = knob / 2.0, .border = QColor(0, 0, 0, 0x14), .borderWidth = 1.0}, dpr);
    parent->appendChildNode(slide);
}

void ToggleItem::patchBack(QSGNode* back) const {
    if (m_kind != Switch) return;
    const qreal travel = ScenePaint::dp(kTrackWidth) - ScenePaint::dp(kKnob) - 2.0 * ScenePaint::dp(kKnobInset);
    for (QSGNode* child = back->firstChild(); child; child = child->nextSibling()) {
        if (child->type() == QSGNode::OpacityNodeType) {
            static_cast<QSGOpacityNode*>(child)->setOpacity(m_track.value());
        } else if (child->type() == QSGNode::TransformNodeType) {
            QMatrix4x4 matrix;
            matrix.translate(float(travel * m_knob.value()), 0.0F);
            static_cast<QSGTransformNode*>(child)->setMatrix(matrix);
        }
    }
}

void ToggleItem::paintRing(QSGNode* parent, QQuickWindow* window, const QRectF& slot, const CheckLook& look, qreal dpr) {
    const auto* theme = ThemeManager::s_instance;
    const QSizeF ring(ScenePaint::dp(kRing), ScenePaint::dp(kRing));
    const QRectF area(ScenePaint::centered(slot, ring), ring);
    ScenePaint::addBox(parent, window, area,
                       {.fill = Qt::transparent, .radius = ring.width() / 2.0,
                        .border = look.checked || look.hovered ? theme->uiAccentColor() : theme->inactiveSubtleColor(), .borderWidth = kThinRing}, dpr);
    if (!look.checked) return;
    const QSizeF dot(ScenePaint::dp(kRingDot), ScenePaint::dp(kRingDot));
    ScenePaint::addBox(parent, window, QRectF(ScenePaint::centered(area, dot), dot), {.fill = theme->uiAccentColor(), .radius = dot.width() / 2.0}, dpr);
}

void ToggleItem::paintCheck(QSGNode* parent, QQuickWindow* window, const QRectF& box, const CheckLook& look, qreal dpr) {
    const auto* theme = ThemeManager::s_instance;
    const QColor fill = !look.checked ? theme->surfaceColor() : (look.enabled ? theme->uiAccentColor() : theme->activeDisabledColor());
    const QColor border = look.focused ? theme->accentColor()
                                       : (look.hovered && look.enabled ? theme->activenessColor() : theme->inactiveSubtleColor());
    ScenePaint::addBox(parent, window, box,
                       {.fill = fill, .radius = look.round ? box.width() / 2.0 : (look.checked ? qreal(ScenePaint::dp(3)) : 2.5),
                        .border = border, .borderWidth = look.focused ? 2.0 : (look.checked ? 0.0 : kThinRing)}, dpr);
    if (!look.checked) return;
    const QSizeF mark(ScenePaint::dp(14), ScenePaint::dp(14));
    ScenePaint::addIcon(parent, window, QStringLiteral("check"), Qt::white, QRectF(ScenePaint::centered(box, mark), mark), dpr);
}

}

#include "message_action_bar_item.h"

#include "scene_paint.h"
#include "platform/language.h"
#include "platform/theme_manager.h"
#include "platform/tooltip_controller.h"

#include <QCursor>
#include <QHoverEvent>
#include <QMouseEvent>
#include <QQmlContext>
#include <QQmlEngine>
#include <QSGNode>

#include <utility>

namespace Zalos::Core::Paint {

using Platform::ThemeManager;
using Platform::TooltipController;

namespace {

using ActionZone = MessageActionBarItem::Zone;

constexpr int kActionBarHeight = 22;
constexpr int kActionBarPadding = 4;
constexpr int kActionWidth = 20;
constexpr int kActionHeight = 18;
constexpr int kActionGap = 1;
constexpr int kActionIcon = 13;
constexpr int kActionTipDelay = 400;
constexpr std::array kActionZones{ActionZone::Reply, ActionZone::Forward, ActionZone::More};

QString actionIcon(ActionZone zone) {
    switch (zone) {
    case ActionZone::Reply: return QStringLiteral("reply");
    case ActionZone::Forward: return QStringLiteral("forward");
    case ActionZone::More: return QStringLiteral("more_horiz");
    case ActionZone::None: break;
    }
    return {};
}

QString actionLabel(ActionZone zone) {
    switch (zone) {
    case ActionZone::Reply: return Platform::L("Trả lời", "Reply");
    case ActionZone::Forward: return Platform::L("Chuyển tiếp", "Forward");
    case ActionZone::More: return Platform::L("Thêm", "More");
    case ActionZone::None: break;
    }
    return {};
}

class ActionBarPart : public DrawnItem {
public:
    ActionBarPart(MessageActionBarItem* bar, ActionZone zone) : DrawnItem(bar), m_bar(bar), m_zone(zone) {
        setCursor(Qt::PointingHandCursor);
    }

protected:
    Access access() const override { return {QAccessible::Button, actionLabel(m_zone)}; }
    void accessClick() override { m_bar->trigger(m_zone, m_bar->zoneArea(m_zone).center()); }

private:
    MessageActionBarItem* m_bar;
    ActionZone m_zone;
};

}

MessageActionBarItem::MessageActionBarItem(QQuickItem* parent) : PressableItem(parent) {
    setObjectName(QStringLiteral("messageActions"));
    unsetCursor();
    for (const Zone zone : kActionZones) m_parts[size_t(zone)] = new ActionBarPart(this, zone);
    followLanguage();
}

MessageActionBarItem::~MessageActionBarItem() {
    hideTip();
}

bool MessageActionBarItem::offers(Zone zone) const {
    switch (zone) {
    case Zone::Reply: return m_canReply;
    case Zone::Forward: return m_canForward;
    case Zone::More: return true;
    case Zone::None: break;
    }
    return false;
}

QRectF MessageActionBarItem::zoneArea(Zone zone) const {
    return offers(zone) ? QRectF(part(zone)->position(), part(zone)->size()) : QRectF();
}

MessageActionBarItem::Zone MessageActionBarItem::zoneAt(const QPointF& position) const {
    for (const Zone zone : kActionZones) {
        if (zoneArea(zone).contains(position)) return zone;
    }
    return Zone::None;
}

void MessageActionBarItem::componentComplete() {
    if (QQmlContext* context = qmlContext(this)) {
        for (DrawnItem* item : m_parts) QQmlEngine::setContextForObject(item, context);
    }
    PressableItem::componentComplete();
}

void MessageActionBarItem::measure() {
    const QSizeF button(ScenePaint::dp(kActionWidth), ScenePaint::dp(kActionHeight));
    const qreal step = button.width() + ScenePaint::dp(kActionGap);
    const int count = 1 + int(m_canReply) + int(m_canForward);
    const QSizeF row(count * step - ScenePaint::dp(kActionGap), button.height());
    const QSizeF bar(row.width() + ScenePaint::dp(kActionBarPadding), ScenePaint::dp(kActionBarHeight));
    setImplicitSize(bar.width(), bar.height());
    QPointF at = ScenePaint::centered(QRectF(QPointF(0.0, 0.0), bar), row);
    for (const Zone zone : kActionZones) {
        DrawnItem* item = part(zone);
        item->setVisible(offers(zone));
        if (!offers(zone)) continue;
        item->setPosition(at);
        item->setSize(button);
        item->syncAccess();
        at.rx() += step;
    }
    if (m_zone != Zone::None && !offers(m_zone)) setZone(Zone::None);
    else showTip();
}

void MessageActionBarItem::trigger(Zone zone, const QPointF& position) {
    if (!offers(zone) || !isEnabled()) return;
    if (zone == Zone::Reply) {
        emit replyRequested();
    } else if (zone == Zone::Forward) {
        emit forwardRequested();
    } else {
        const QPointF local = position - part(zone)->position();
        emit menuRequested(part(zone), local.x(), local.y());
    }
}

void MessageActionBarItem::showTip() const {
    auto* tips = TooltipController::s_instance;
    if (tips && m_zone != Zone::None) tips->show(part(m_zone), actionLabel(m_zone), kActionTipDelay);
}

void MessageActionBarItem::hideTip() const {
    auto* tips = TooltipController::s_instance;
    if (tips && m_zone != Zone::None) tips->hide(part(m_zone));
}

void MessageActionBarItem::setZone(Zone zone) {
    if (m_zone == zone) return;
    hideTip();
    m_zone = zone;
    repaint();
    showTip();
}

void MessageActionBarItem::track(const QPointF& position) {
    const Zone zone = zoneAt(position);
    setZone(m_pressedZone == Zone::None || m_pressedZone == zone ? zone : Zone::None);
}

void MessageActionBarItem::stateChanged() {
    if (!hovered() && !pressed()) setZone(Zone::None);
}

void MessageActionBarItem::hoverEnterEvent(QHoverEvent* event) {
    PressableItem::hoverEnterEvent(event);
    track(event->position());
}

void MessageActionBarItem::hoverMoveEvent(QHoverEvent* event) {
    hoverEnterEvent(event);
}

void MessageActionBarItem::mousePressEvent(QMouseEvent* event) {
    m_pressedZone = zoneAt(event->position());
    if (m_pressedZone == Zone::None) {
        event->ignore();
        return;
    }
    PressableItem::mousePressEvent(event);
    track(event->position());
}

void MessageActionBarItem::mouseDoubleClickEvent(QMouseEvent* event) {
    mousePressEvent(event);
}

void MessageActionBarItem::mouseMoveEvent(QMouseEvent* event) {
    track(event->position());
}

void MessageActionBarItem::mouseReleaseEvent(QMouseEvent* event) {
    const Zone pressedZone = std::exchange(m_pressedZone, Zone::None);
    PressableItem::mouseUngrabEvent();
    if (hovered()) track(event->position());
    if (pressedZone != Zone::None && pressedZone == zoneAt(event->position())) trigger(pressedZone, event->position());
}

void MessageActionBarItem::mouseUngrabEvent() {
    const bool taken = std::exchange(m_pressedZone, Zone::None) != Zone::None;
    PressableItem::mouseUngrabEvent();
    if (taken) setZone(Zone::None);
}

void MessageActionBarItem::paintBack(QSGNode* parent, qreal dpr) const {
    const auto* theme = ThemeManager::s_instance;
    ScenePaint::addBox(parent, window(), boundingRect(),
                       {.fill = theme->reactionSurfaceColor(), .radius = height() / 2.0, .border = theme->borderColor(), .borderWidth = 1.0}, dpr);
}

void MessageActionBarItem::paintFront(QSGNode* parent, qreal dpr) const {
    const auto* theme = ThemeManager::s_instance;
    const QSizeF icon(ScenePaint::dp(kActionIcon), ScenePaint::dp(kActionIcon));
    for (const Zone zone : kActionZones) {
        const QRectF area = zoneArea(zone);
        if (area.isEmpty()) continue;
        const bool lit = zone == m_zone;
        if (lit) ScenePaint::addBox(parent, window(), area, {.fill = theme->inputFillHoverColor(), .radius = area.height() / 2.0}, dpr);
        ScenePaint::addIcon(parent, window(), actionIcon(zone), lit ? theme->textColor() : theme->secondaryTextColor(),
                            QRectF(ScenePaint::centered(area, icon), icon), dpr);
    }
}

}

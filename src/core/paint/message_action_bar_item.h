#pragma once

#include "pressable_item.h"

#include <QPointF>
#include <QRectF>

#include <array>

namespace Zalos::Core::Paint {

class MessageActionBarItem : public PressableItem {
    Q_OBJECT
    QML_NAMED_ELEMENT(MessageActionBarItem)
    Q_PROPERTY(bool canReply READ canReply WRITE setCanReply NOTIFY canReplyChanged FINAL)
    Q_PROPERTY(bool canForward READ canForward WRITE setCanForward NOTIFY canForwardChanged FINAL)

public:
    enum class Zone : quint8 { Reply, Forward, More, None };

    explicit MessageActionBarItem(QQuickItem* parent = nullptr);
    ~MessageActionBarItem() override;

    bool canReply() const { return m_canReply; }
    void setCanReply(bool value) { assign(m_canReply, value, &MessageActionBarItem::canReplyChanged); }
    bool canForward() const { return m_canForward; }
    void setCanForward(bool value) { assign(m_canForward, value, &MessageActionBarItem::canForwardChanged); }
    Zone hoveredZone() const { return m_zone; }
    bool offers(Zone zone) const;
    QRectF zoneArea(Zone zone) const;
    void trigger(Zone zone, const QPointF& position);

signals:
    void canReplyChanged();
    void canForwardChanged();
    void replyRequested();
    void forwardRequested();
    void menuRequested(QQuickItem* anchor, qreal x, qreal y);

protected:
    void componentComplete() override;
    void measure() override;
    void stateChanged() override;
    void paintBack(QSGNode* parent, qreal dpr) const override;
    void paintFront(QSGNode* parent, qreal dpr) const override;
    void hoverEnterEvent(QHoverEvent* event) override;
    void hoverMoveEvent(QHoverEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    void mouseUngrabEvent() override;

private:
    DrawnItem* part(Zone zone) const { return m_parts[size_t(zone)]; }
    Zone zoneAt(const QPointF& position) const;
    void track(const QPointF& position);
    void setZone(Zone zone);
    void showTip() const;
    void hideTip() const;

    std::array<DrawnItem*, 3> m_parts{};
    Zone m_zone{Zone::None};
    Zone m_pressedZone{Zone::None};
    bool m_canReply{false};
    bool m_canForward{false};
};

}

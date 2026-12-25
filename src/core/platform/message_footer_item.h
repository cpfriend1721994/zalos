#pragma once

#include <QColor>
#include <QQuickItem>
#include <QtQml/qqmlregistration.h>

namespace Zalos::Core::Platform {

class MessageFooterItem : public QQuickItem {
    Q_OBJECT
    QML_NAMED_ELEMENT(MessageFooterItem)
    Q_PROPERTY(QString timeText READ timeText WRITE setTimeText NOTIFY timeTextChanged FINAL)
    Q_PROPERTY(QString statusText READ statusText WRITE setStatusText NOTIFY statusTextChanged FINAL)
    Q_PROPERTY(QColor statusColor READ statusColor WRITE setStatusColor NOTIFY statusColorChanged FINAL)
    Q_PROPERTY(bool statusDrawn READ statusDrawn WRITE setStatusDrawn NOTIFY statusDrawnChanged FINAL)
    Q_PROPERTY(bool seenSlot READ seenSlot WRITE setSeenSlot NOTIFY seenSlotChanged FINAL)
    Q_PROPERTY(int seenCount READ seenCount WRITE setSeenCount NOTIFY seenCountChanged FINAL)
    Q_PROPERTY(qreal timeWidth READ timeWidth NOTIFY layoutChanged FINAL)
    Q_PROPERTY(qreal seenX READ seenX NOTIFY layoutChanged FINAL)
    Q_PROPERTY(qreal statusX READ statusX NOTIFY layoutChanged FINAL)
    Q_PROPERTY(bool timeHovered READ timeHovered NOTIFY timeHoveredChanged FINAL)

public:
    explicit MessageFooterItem(QQuickItem* parent = nullptr);
    ~MessageFooterItem() override = default;

    QString timeText() const { return m_timeText; }
    void setTimeText(const QString& text) { assign(m_timeText, text, &MessageFooterItem::timeTextChanged); }
    QString statusText() const { return m_statusText; }
    void setStatusText(const QString& text) { assign(m_statusText, text, &MessageFooterItem::statusTextChanged); }
    QColor statusColor() const { return m_statusColor; }
    void setStatusColor(const QColor& color) { assign(m_statusColor, color, &MessageFooterItem::statusColorChanged); }
    bool statusDrawn() const { return m_statusDrawn; }
    void setStatusDrawn(bool drawn) { assign(m_statusDrawn, drawn, &MessageFooterItem::statusDrawnChanged); }
    bool seenSlot() const { return m_seenSlot; }
    void setSeenSlot(bool slot) { assign(m_seenSlot, slot, &MessageFooterItem::seenSlotChanged); }
    int seenCount() const { return m_seenCount; }
    void setSeenCount(int count) { assign(m_seenCount, count, &MessageFooterItem::seenCountChanged); }
    qreal timeWidth() const { return m_timeWidth; }
    qreal seenX() const { return m_seenX; }
    qreal statusX() const { return m_statusX; }
    bool timeHovered() const { return m_timeHovered; }

signals:
    void timeTextChanged();
    void statusTextChanged();
    void statusColorChanged();
    void statusDrawnChanged();
    void seenSlotChanged();
    void seenCountChanged();
    void layoutChanged();
    void timeHoveredChanged();

protected:
    void componentComplete() override;
    void hoverEnterEvent(QHoverEvent* event) override;
    void hoverMoveEvent(QHoverEvent* event) override;
    void hoverLeaveEvent(QHoverEvent* event) override;
    QSGNode* updatePaintNode(QSGNode* oldNode, UpdatePaintNodeData* data) override;
    void geometryChange(const QRectF& newGeometry, const QRectF& oldGeometry) override;
    void itemChange(ItemChange change, const ItemChangeData& value) override;

private:
    template <typename T>
    void assign(T& field, const T& value, void (MessageFooterItem::*changed)()) {
        if (field == value) return;
        field = value;
        relayout();
        emit (this->*changed)();
    }

    void relayout();
    void trackHover(QHoverEvent* event);
    void setTimeHovered(bool hovered);

    QString m_timeText;
    QString m_statusText;
    QColor m_statusColor;
    qreal m_timeWidth{0.0};
    qreal m_seenX{0.0};
    qreal m_statusX{0.0};
    int m_seenCount{0};
    bool m_seenSlot{false};
    bool m_statusDrawn{true};
    bool m_timeHovered{false};
};

}

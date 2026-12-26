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
    struct Content {
        QString timeText;
        QString statusText;
        QColor statusColor;
        int seenCount{0};
        bool seenSlot{false};
        bool statusDrawn{true};
    };
    struct Metrics {
        qreal timeWidth{0.0};
        qreal seenX{0.0};
        qreal statusX{0.0};
        QSizeF size;
    };

    static Metrics measure(const Content& content);
    static void paint(QSGNode* parent, QQuickWindow* window, const Content& content, const Metrics& metrics, const QRectF& box);

    explicit MessageFooterItem(QQuickItem* parent = nullptr);
    ~MessageFooterItem() override = default;

    QString timeText() const { return m_content.timeText; }
    void setTimeText(const QString& text) { assign(m_content.timeText, text, &MessageFooterItem::timeTextChanged); }
    QString statusText() const { return m_content.statusText; }
    void setStatusText(const QString& text) { assign(m_content.statusText, text, &MessageFooterItem::statusTextChanged); }
    QColor statusColor() const { return m_content.statusColor; }
    void setStatusColor(const QColor& color) { assign(m_content.statusColor, color, &MessageFooterItem::statusColorChanged); }
    bool statusDrawn() const { return m_content.statusDrawn; }
    void setStatusDrawn(bool drawn) { assign(m_content.statusDrawn, drawn, &MessageFooterItem::statusDrawnChanged); }
    bool seenSlot() const { return m_content.seenSlot; }
    void setSeenSlot(bool slot) { assign(m_content.seenSlot, slot, &MessageFooterItem::seenSlotChanged); }
    int seenCount() const { return m_content.seenCount; }
    void setSeenCount(int count) { assign(m_content.seenCount, count, &MessageFooterItem::seenCountChanged); }
    qreal timeWidth() const { return m_metrics.timeWidth; }
    qreal seenX() const { return m_metrics.seenX; }
    qreal statusX() const { return m_metrics.statusX; }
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

    Content m_content;
    Metrics m_metrics;
    bool m_timeHovered{false};
};

}

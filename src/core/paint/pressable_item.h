#pragma once

#include "drawn_item.h"

namespace Zalos::Core::Paint {

class PressableItem : public DrawnItem {
    Q_OBJECT
    QML_ANONYMOUS
    Q_PROPERTY(bool hovered READ hovered NOTIFY hoveredChanged FINAL)
    Q_PROPERTY(bool pressed READ pressed NOTIFY pressedChanged FINAL)
    Q_PROPERTY(QString tooltip READ tooltip WRITE setTooltip NOTIFY tooltipChanged FINAL)
    Q_PROPERTY(int tooltipDelay READ tooltipDelay WRITE setTooltipDelay NOTIFY tooltipDelayChanged FINAL)

public:
    explicit PressableItem(QQuickItem* parent = nullptr);
    ~PressableItem() override;

    bool hovered() const { return m_hovered; }
    bool pressed() const { return m_pressed; }
    QString tooltip() const { return m_tooltip; }
    void setTooltip(const QString& tooltip);
    int tooltipDelay() const { return m_tooltipDelay; }
    void setTooltipDelay(int delay);
    Q_INVOKABLE void click();
    bool contains(const QPointF& point) const override;

signals:
    void hoveredChanged();
    void pressedChanged();
    void tooltipChanged();
    void tooltipDelayChanged();
    void pressStarted();
    void clicked();

protected:
    void accessClick() override { click(); }
    virtual void activate() { emit clicked(); }
    virtual void stateChanged() { repaintBack(); }
    void frame() override { repaintBack(); }
    bool animating() const override { return m_hover.running(); }
    void repaint() override;
    virtual qreal touchMargin() const { return 0.0; }
    virtual void paintBack(QSGNode* parent, qreal dpr) const;
    virtual void patchBack(QSGNode* back) const;
    virtual void paintFront(QSGNode* parent, qreal dpr) const;

    void repaintBack();
    void setInert();
    void setDisabledCursor(Qt::CursorShape shape);
    void setHoverFade(int duration) { m_hoverFade = duration; }
    void setFocusOnPress(bool focus) { m_focusOnPress = focus; }
    qreal hoverProgress() const { return m_hover.value(); }
    void updateOverlay(bool shown);
    void noteOverlay(bool built) const { m_overlayBuilt = built; }

    void hoverEnterEvent(QHoverEvent* event) override;
    void hoverLeaveEvent(QHoverEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    void mouseUngrabEvent() override;
    void keyPressEvent(QKeyEvent* event) override;
    void itemChange(ItemChange change, const ItemChangeData& value) override;
    QSGNode* updatePaintNode(QSGNode* oldNode, UpdatePaintNodeData* data) override;

private:
    void setHovered(bool hovered, bool animated);
    void setPressed(bool pressed);
    void syncTooltip();

    Tween m_hover;
    QString m_tooltip;
    int m_tooltipDelay{350};
    int m_hoverFade{0};
    Qt::CursorShape m_disabledCursor{Qt::ArrowCursor};
    bool m_hovered{false};
    mutable bool m_overlayBuilt{false};
    bool m_pressed{false};
    bool m_inert{false};
    bool m_focusOnPress{false};
    bool m_backDirty{true};
    bool m_frontDirty{true};
};

}

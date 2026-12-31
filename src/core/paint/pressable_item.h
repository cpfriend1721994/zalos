#pragma once

#include "drawn_item.h"

namespace Zalos::Core::Paint {

class PressableItem : public DrawnItem {
    Q_OBJECT
    QML_ANONYMOUS
    Q_PROPERTY(bool hovered READ hovered NOTIFY hoveredChanged FINAL)
    Q_PROPERTY(bool pressed READ pressed NOTIFY pressedChanged FINAL)

public:
    explicit PressableItem(QQuickItem* parent = nullptr);
    ~PressableItem() override = default;

    bool hovered() const { return m_hovered; }
    bool pressed() const { return m_pressed; }
    Q_INVOKABLE void click();
    bool contains(const QPointF& point) const override;

signals:
    void hoveredChanged();
    void pressedChanged();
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

    Tween m_hover;
    int m_hoverFade{0};
    Qt::CursorShape m_disabledCursor{Qt::ArrowCursor};
    bool m_hovered{false};
    bool m_pressed{false};
    bool m_inert{false};
    bool m_focusOnPress{false};
    bool m_backDirty{true};
    bool m_frontDirty{true};
};

}

#pragma once

#include <QBasicTimer>
#include <QElapsedTimer>
#include <QQuickItem>
#include <QtQml/qqmlregistration.h>

namespace Zalos::Core::Platform {

class Tween {
public:
    enum class Curve : quint8 { Linear = 1, OutQuad = 2, OutCubic = 3 };

    explicit Tween(Curve curve = Curve::Linear, qreal start = 0.0) : m_from(start), m_to(start), m_curve(curve) {}

    qreal value() const;
    qreal target() const { return m_to; }
    bool running() const { return m_duration > 0 && m_clock.elapsed() < m_duration; }
    void go(qreal target, int duration);
    void jump(qreal target);

private:
    QElapsedTimer m_clock;
    qreal m_from{0.0};
    qreal m_to{0.0};
    int m_duration{0};
    Curve m_curve{Curve::Linear};
};

class PressableItem : public QQuickItem {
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
    virtual void activate() { emit clicked(); }
    virtual void measure() {}
    virtual void stateChanged() { repaintBack(); }
    virtual void frame() { repaintBack(); }
    virtual bool animating() const { return m_hover.running(); }
    virtual qreal touchMargin() const { return 0.0; }
    virtual void paintBack(QSGNode* parent, qreal dpr) const;
    virtual void paintFront(QSGNode* parent, qreal dpr) const;

    void refresh();
    void repaintBack();
    void repaint();
    void run(Tween& tween, qreal target, int duration);
    void setInert();
    void setDisabledCursor(Qt::CursorShape shape);
    void setHoverFade(int duration) { m_hoverFade = duration; }
    void setFocusOnPress(bool focus) { m_focusOnPress = focus; }
    qreal hoverProgress() const { return m_hover.value(); }

    template <typename Owner, typename T, typename V>
    void assign(T& field, const V& value, void (Owner::*changed)()) {
        if (field == value) return;
        field = value;
        refresh();
        emit (static_cast<Owner*>(this)->*changed)();
    }

    void componentComplete() override;
    void hoverEnterEvent(QHoverEvent* event) override;
    void hoverLeaveEvent(QHoverEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    void mouseUngrabEvent() override;
    void keyPressEvent(QKeyEvent* event) override;
    void timerEvent(QTimerEvent* event) override;
    void geometryChange(const QRectF& newGeometry, const QRectF& oldGeometry) override;
    void itemChange(ItemChange change, const ItemChangeData& value) override;
    QSGNode* updatePaintNode(QSGNode* oldNode, UpdatePaintNodeData* data) override;

private:
    void setHovered(bool hovered, bool animated);
    void setPressed(bool pressed);

    QBasicTimer m_timer;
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

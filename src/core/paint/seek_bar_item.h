#pragma once

#include "pressable_item.h"

namespace Zalos::Core::Paint {

class SeekBarItem : public PressableItem {
    Q_OBJECT
    QML_NAMED_ELEMENT(SeekBarItem)
    Q_PROPERTY(qreal position READ position WRITE setPosition NOTIFY positionChanged FINAL)
    Q_PROPERTY(qreal shownPosition READ shownPosition NOTIFY shownPositionChanged FINAL)

public:
    explicit SeekBarItem(QQuickItem* parent = nullptr);
    ~SeekBarItem() override = default;

    qreal position() const { return m_position; }
    void setPosition(qreal position);
    qreal shownPosition() const { return pressed() ? m_dragged : m_position; }

signals:
    void positionChanged();
    void shownPositionChanged();
    void seekRequested(qreal position);

protected:
    void measure() override;
    void stateChanged() override;
    void paintBack(QSGNode* parent, qreal dpr) const override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;

private:
    qreal positionAt(qreal x) const;
    void grabAt(qreal x);

    qreal m_position{0.0};
    qreal m_dragged{0.0};
};

}

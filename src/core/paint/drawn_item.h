#pragma once

#include "tween.h"

#include <QBasicTimer>
#include <QQuickItem>
#include <QtQml/qqmlregistration.h>

namespace Zalos::Core::Paint {

class DrawnItem : public QQuickItem {
    Q_OBJECT
    QML_ANONYMOUS

public:
    explicit DrawnItem(QQuickItem* parent = nullptr);
    ~DrawnItem() override = default;

protected:
    virtual bool ready() const { return isComponentComplete(); }
    virtual void measure() {}
    virtual void repaint() { update(); }
    virtual bool animating() const { return false; }
    virtual void frame() { update(); }

    void refresh();
    void run(Tween& tween, qreal target, int duration);

    template <typename Owner, typename T, typename V>
    bool assign(T& field, const V& value, void (Owner::*changed)()) {
        if (field == value) return false;
        field = value;
        refresh();
        emit (static_cast<Owner*>(this)->*changed)();
        return true;
    }

    void componentComplete() override;
    void timerEvent(QTimerEvent* event) override;
    void geometryChange(const QRectF& newGeometry, const QRectF& oldGeometry) override;
    void itemChange(ItemChange change, const ItemChangeData& value) override;

private:
    QBasicTimer m_frameTimer;
};

}

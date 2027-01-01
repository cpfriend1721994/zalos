#pragma once

#include "tween.h"

#include <QAccessible>
#include <QBasicTimer>
#include <QQuickItem>
#include <QString>
#include <QtQml/qqmlregistration.h>

#include <memory>

namespace Zalos::Core::Paint {

class DrawnItem : public QQuickItem {
    Q_OBJECT
    QML_ANONYMOUS

public:
    struct Access {
        QAccessible::Role role{QAccessible::NoRole};
        QString name;
        bool checkable{false};
        bool checked{false};
    };

    explicit DrawnItem(QQuickItem* parent = nullptr);
    ~DrawnItem() override;

    void syncAccess();

protected slots:
    virtual void accessClick() {}

protected:
    virtual bool ready() const { return isComponentComplete(); }
    virtual void measure() {}
    virtual void repaint() { update(); }
    virtual bool animating() const { return false; }
    virtual void frame() { update(); }

    void refresh();
    void refreshPaint();
    void followLanguage();
    void run(Tween& tween, qreal target, int duration);
    virtual void markThemeDirty() {}
    virtual Access access() const { return {}; }

    template <typename Owner, typename T, typename V>
    bool assign(T& field, const V& value, void (Owner::*changed)()) {
        if (field == value) return false;
        field = value;
        refresh();
        emit (static_cast<Owner*>(this)->*changed)();
        return true;
    }

    template <typename Owner, typename T, typename V>
    bool assignPaint(T& field, const V& value, void (Owner::*changed)()) {
        if (field == value) return false;
        field = value;
        refreshPaint();
        emit (static_cast<Owner*>(this)->*changed)();
        return true;
    }

    template <typename Owner, typename T, typename V>
    bool assignQuiet(T& field, const V& value, void (Owner::*changed)()) {
        if (field == value) return false;
        field = value;
        emit (static_cast<Owner*>(this)->*changed)();
        return true;
    }

    void componentComplete() override;
    void timerEvent(QTimerEvent* event) override;
    void geometryChange(const QRectF& newGeometry, const QRectF& oldGeometry) override;
    void itemChange(ItemChange change, const ItemChangeData& value) override;

private:
    void onThemeChanged();

    struct AccessLink;

    std::unique_ptr<AccessLink> m_access;
    QBasicTimer m_frameTimer;
    bool m_themeDirty{false};
};

}

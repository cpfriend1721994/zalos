#pragma once

#include <QPointer>
#include <QQuickItem>
#include <QtQml/qqmlregistration.h>

namespace Zalos::Core::Platform {

class SmoothScroll;

class ZScrollBarBase : public QQuickItem {
    Q_OBJECT
    QML_NAMED_ELEMENT(ZScrollBarBase)
    Q_PROPERTY(int policy READ policy WRITE setPolicy NOTIFY policyChanged FINAL)
    Q_PROPERTY(int orientation READ orientation WRITE setOrientation NOTIFY orientationChanged FINAL)
    Q_PROPERTY(qreal position READ position WRITE setPosition NOTIFY positionChanged FINAL)
    Q_PROPERTY(qreal size READ size WRITE setSize NOTIFY sizeChanged FINAL)
    Q_PROPERTY(bool active READ active WRITE setActive NOTIFY activeChanged FINAL)
    Q_PROPERTY(QQuickItem* flickable READ flickable WRITE setFlickable NOTIFY flickableChanged FINAL)

public:
    explicit ZScrollBarBase(QQuickItem* parent = nullptr);

    int policy() const { return m_policy; }
    void setPolicy(int policy);
    int orientation() const { return m_orientation; }
    void setOrientation(int orientation);
    qreal position() const { return m_position; }
    void setPosition(qreal position);
    qreal size() const { return m_size; }
    void setSize(qreal size);
    bool active() const { return m_active; }
    void setActive(bool active);
    QQuickItem* flickable() const { return m_flickable.data(); }
    void setFlickable(QQuickItem* flickable);

signals:
    void policyChanged();
    void orientationChanged();
    void positionChanged();
    void sizeChanged();
    void activeChanged();
    void flickableChanged();

private:
    int m_policy{0};
    int m_orientation{Qt::Vertical};
    qreal m_position{0.0};
    qreal m_size{1.0};
    bool m_active{false};
    QPointer<QQuickItem> m_flickable;
};

class ZScrollAttached : public QObject {
    Q_OBJECT
    QML_ANONYMOUS
    Q_PROPERTY(Zalos::Core::Platform::ZScrollBarBase* vertical READ vertical WRITE setVertical NOTIFY verticalChanged FINAL)
    Q_PROPERTY(Zalos::Core::Platform::ZScrollBarBase* horizontal READ horizontal WRITE setHorizontal NOTIFY horizontalChanged FINAL)
    Q_PROPERTY(bool smooth READ smooth WRITE setSmooth NOTIFY smoothChanged FINAL)
    Q_PROPERTY(bool scrolling READ scrolling NOTIFY scrollingChanged FINAL)

public:
    explicit ZScrollAttached(QObject* parent = nullptr);
    ~ZScrollAttached() override;

    ZScrollBarBase* vertical() const { return m_vertical.data(); }
    void setVertical(ZScrollBarBase* bar);

    ZScrollBarBase* horizontal() const { return m_horizontal.data(); }
    void setHorizontal(ZScrollBarBase* bar);

    bool smooth() const { return m_smooth != nullptr; }
    void setSmooth(bool smooth);
    bool scrolling() const { return m_scrolling; }

signals:
    void verticalChanged();
    void horizontalChanged();
    void smoothChanged();
    void scrollingChanged();
    void scrollEnded();

private slots:
    void syncVertical();
    void syncHorizontal();
    void syncMoving();

private:
    void attachBar(ZScrollBarBase* bar, bool isVertical);
    void syncBar(ZScrollBarBase* bar, bool isVertical);

    QPointer<QQuickItem> m_flickable;
    QPointer<ZScrollBarBase> m_vertical;
    QPointer<ZScrollBarBase> m_horizontal;
    QObject* m_visibleArea{nullptr};
    SmoothScroll* m_smooth{nullptr};
    bool m_scrolling{false};
};

class ZScroll : public QObject {
    Q_OBJECT
    QML_NAMED_ELEMENT(ZScroll)
    QML_UNCREATABLE("ZScroll is only available via attached properties.")
    QML_ATTACHED(ZScrollAttached)

public:
    enum Policy {
        AsNeeded = 0,
        AlwaysOff = 1,
        AlwaysOn = 2,
    };
    Q_ENUM(Policy)

    static ZScrollAttached* qmlAttachedProperties(QObject* object);
};

}

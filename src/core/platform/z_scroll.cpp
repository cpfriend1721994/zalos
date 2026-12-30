#include "platform/z_scroll.h"

#include "platform/smooth_scroll.h"

#include <QMetaMethod>
#include <QVariant>

#include <utility>

namespace Zalos::Core::Platform {

namespace {

qreal readProp(const QObject* obj, const char* name, qreal fallback = 0.0) {
    if (!obj) return fallback;
    const QVariant v = obj->property(name);
    return v.isValid() ? v.toReal() : fallback;
}

}

ZScrollBarBase::ZScrollBarBase(QQuickItem* parent) : QQuickItem(parent) {}

void ZScrollBarBase::setPolicy(int policy) {
    if (m_policy == policy) return;
    m_policy = policy;
    emit policyChanged();
}

void ZScrollBarBase::setOrientation(int orientation) {
    if (m_orientation == orientation) return;
    m_orientation = orientation;
    emit orientationChanged();
}

void ZScrollBarBase::setPosition(qreal position) {
    if (qFuzzyCompare(1.0 + m_position, 1.0 + position)) return;
    m_position = position;
    emit positionChanged();
}

void ZScrollBarBase::setSize(qreal size) {
    if (qFuzzyCompare(1.0 + m_size, 1.0 + size)) return;
    m_size = size;
    emit sizeChanged();
}

void ZScrollBarBase::setActive(bool active) {
    if (m_active == active) return;
    m_active = active;
    emit activeChanged();
}

void ZScrollBarBase::setFlickable(QQuickItem* flickable) {
    if (m_flickable == flickable) return;
    m_flickable = flickable;
    emit flickableChanged();
}

ZScrollAttached::ZScrollAttached(QObject* parent) : QObject(parent), m_flickable(qobject_cast<QQuickItem*>(parent)) {
    if (!m_flickable) return;
    m_visibleArea = m_flickable->property("visibleArea").value<QObject*>();
    connect(m_flickable, &QQuickItem::widthChanged, this, [this]() {
        syncBar(m_vertical, true);
        syncBar(m_horizontal, false);
    });
    connect(m_flickable, &QQuickItem::heightChanged, this, [this]() {
        syncBar(m_vertical, true);
        syncBar(m_horizontal, false);
    });
    if (m_visibleArea) {
        connect(m_visibleArea, SIGNAL(yPositionChanged(qreal)), this, SLOT(syncVertical()));
        connect(m_visibleArea, SIGNAL(heightRatioChanged(qreal)), this, SLOT(syncVertical()));
        connect(m_visibleArea, SIGNAL(xPositionChanged(qreal)), this, SLOT(syncHorizontal()));
        connect(m_visibleArea, SIGNAL(widthRatioChanged(qreal)), this, SLOT(syncHorizontal()));
    }
    const QMetaObject* fmo = m_flickable->metaObject();
    if (fmo->indexOfSignal("movingChanged()") >= 0) {
        connect(m_flickable, SIGNAL(movingChanged()), this, SLOT(syncMoving()));
    }
}

ZScrollAttached::~ZScrollAttached() = default;

void ZScrollAttached::syncVertical() {
    syncBar(m_vertical, true);
}

void ZScrollAttached::syncHorizontal() {
    syncBar(m_horizontal, false);
}

void ZScrollAttached::syncMoving() {
    if (!m_flickable) return;
    const bool active = m_flickable->property("moving").toBool() || (m_smooth && m_smooth->active());
    if (m_vertical) m_vertical->setActive(active);
    if (m_horizontal) m_horizontal->setActive(active);
    if (m_scrolling == active) return;
    m_scrolling = active;
    emit scrollingChanged();
    if (!active) emit scrollEnded();
}

void ZScrollAttached::setSmooth(bool smooth) {
    if (!m_flickable || smooth == (m_smooth != nullptr)) return;
    if (smooth) {
        m_smooth = new SmoothScroll(m_flickable, this);
        connect(m_smooth, &SmoothScroll::activeChanged, this, &ZScrollAttached::syncMoving);
    } else {
        delete std::exchange(m_smooth, nullptr);
        syncMoving();
    }
    emit smoothChanged();
}

void ZScrollAttached::setVertical(ZScrollBarBase* bar) {
    if (m_vertical == bar) return;
    m_vertical = bar;
    attachBar(bar, true);
    emit verticalChanged();
}

void ZScrollAttached::setHorizontal(ZScrollBarBase* bar) {
    if (m_horizontal == bar) return;
    m_horizontal = bar;
    attachBar(bar, false);
    emit horizontalChanged();
}

void ZScrollAttached::attachBar(ZScrollBarBase* bar, bool isVertical) {
    if (!bar || !m_flickable) return;
    if (!bar->parentItem()) bar->setParentItem(m_flickable);
    bar->setZ(qMax<qreal>(bar->z(), 10.0));
    bar->setOrientation(isVertical ? Qt::Vertical : Qt::Horizontal);
    bar->setFlickable(m_flickable.data());
    syncBar(bar, isVertical);
}

void ZScrollAttached::syncBar(ZScrollBarBase* bar, bool isVertical) {
    if (!bar || !m_flickable) return;
    const qreal fw = m_flickable->width();
    const qreal fh = m_flickable->height();
    if (isVertical) {
        const qreal bw = bar->implicitWidth() > 0.0 ? bar->implicitWidth() : bar->width();
        bar->setWidth(bw);
        bar->setHeight(fh);
        bar->setX(fw - bw);
        bar->setY(0.0);
        if (m_visibleArea) {
            bar->setPosition(readProp(m_visibleArea, "yPosition", 0.0));
            bar->setSize(readProp(m_visibleArea, "heightRatio", 1.0));
        }
    } else {
        const qreal bh = bar->implicitHeight() > 0.0 ? bar->implicitHeight() : bar->height();
        bar->setHeight(bh);
        bar->setWidth(fw);
        bar->setX(0.0);
        bar->setY(fh - bh);
        if (m_visibleArea) {
            bar->setPosition(readProp(m_visibleArea, "xPosition", 0.0));
            bar->setSize(readProp(m_visibleArea, "widthRatio", 1.0));
        }
    }
}

ZScrollAttached* ZScroll::qmlAttachedProperties(QObject* object) {
    return new ZScrollAttached(object);
}

}

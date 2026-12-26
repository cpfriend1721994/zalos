#include "wheel_zoom.h"

#include <QVariant>
#include <QWheelEvent>

namespace Zalos::Core::Platform {

WheelZoom::WheelZoom(QObject* parent) : QObject(parent) {}

bool WheelZoom::eventFilter(QObject* watched, QEvent* event) {
    if (event->type() != QEvent::Wheel) return QObject::eventFilter(watched, event);
    auto* wheel = static_cast<QWheelEvent*>(event);
    if ((wheel->modifiers() & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier)) != Qt::ControlModifier) {
        return QObject::eventFilter(watched, event);
    }
    if (watched && watched->property("wheelZoomSuppressed").toBool()) {
        return QObject::eventFilter(watched, event);
    }
    const bool notched = wheel->phase() == Qt::NoScrollPhase && wheel->pixelDelta().isNull();
    const int step = m_steps.take(wheel->angleDelta().y(), wheel->pixelDelta().y(), wheel->phase(), !notched);
    if (step != 0) emit zoomStep(step);
    event->accept();
    return true;
}

}

#include "core/platform/input_activity.h"

#include <QEvent>
#include <QMouseEvent>
#include <QPointingDevice>
#include <QTabletEvent>
#include <QTouchEvent>

namespace Zalos::Core::Platform {

InputActivity::InputActivity(QObject* parent) : QObject(parent) {
    s_instance = this;
}

InputActivity::~InputActivity() {
    if (s_instance == this) s_instance = nullptr;
}

bool InputActivity::touchActive() const {
    return m_touchActive;
}

void InputActivity::setTouchActive(bool active) {
    if (m_touchActive == active) return;
    m_touchActive = active;
    emit touchActiveChanged();
}

bool InputActivity::eventFilter(QObject* watched, QEvent* event) {
    Q_UNUSED(watched)
    switch (event->type()) {
    case QEvent::KeyPress:
    case QEvent::InputMethod:
    case QEvent::MouseMove:
    case QEvent::MouseButtonPress:
    case QEvent::Wheel:
    case QEvent::TouchBegin:
    case QEvent::TouchUpdate:
    case QEvent::TabletMove:
    case QEvent::TabletPress:
        emit used();
        break;
    default:
        break;
    }
    switch (event->type()) {
    case QEvent::KeyPress:
    case QEvent::ShortcutOverride:
        emit activity();
        break;
    case QEvent::MouseButtonPress:
    case QEvent::TouchBegin:
    case QEvent::TabletPress: {
        const auto* pointer = static_cast<QPointerEvent*>(event);
        const QPointingDevice* device = pointer->pointingDevice();
        if (!device) break;
        switch (device->type()) {
        case QInputDevice::DeviceType::TouchScreen:
        case QInputDevice::DeviceType::Stylus:
            setTouchActive(true);
            break;
        case QInputDevice::DeviceType::Mouse:
        case QInputDevice::DeviceType::TouchPad:
            setTouchActive(false);
            break;
        default:
            break;
        }
        break;
    }
    default:
        break;
    }
    return false;
}

}

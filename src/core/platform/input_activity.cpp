#include "core/platform/input_activity.h"

#include <QEvent>

namespace Zalos::Core::Platform {

InputActivity::InputActivity(QObject* parent) : QObject(parent) {}

bool InputActivity::eventFilter(QObject* watched, QEvent* event) {
    Q_UNUSED(watched)
    if (event->type() == QEvent::KeyPress || event->type() == QEvent::ShortcutOverride) emit activity();
    return false;
}

}

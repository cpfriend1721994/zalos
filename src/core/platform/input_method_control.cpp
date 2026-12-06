#include "core/platform/input_method_control.h"

#include <QGuiApplication>
#include <QInputMethod>

namespace Zalos::Core::Platform {

InputMethodControl::InputMethodControl(QObject* parent) : QObject(parent) {
    s_instance = this;
}

void InputMethodControl::commit() {
    if (auto* method = QGuiApplication::inputMethod()) method->commit();
}

void InputMethodControl::reset() {
    if (auto* method = QGuiApplication::inputMethod()) method->reset();
}

}

pragma ComponentBehavior: Bound
import QtQuick
import Zalos

ButtonItem {
    id: control
    opacity: control.enabled || (ThemeManager.systemButtonStyle && control.variant !== "danger") ? 1.0 : 0.5

    Accessible.role: Accessible.Button
    Accessible.name: control.text
    Accessible.focusable: true
    Accessible.onPressAction: control.click()
}

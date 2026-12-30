pragma ComponentBehavior: Bound
import QtQuick
import Zalos

ToggleItem {
    id: root
    kind: ToggleItem.Switch
    opacity: root.enabled ? 1.0 : 0.9

    Accessible.role: Accessible.CheckBox
    Accessible.checked: root.checked
    Accessible.onToggleAction: root.click()
}

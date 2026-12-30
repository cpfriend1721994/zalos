pragma ComponentBehavior: Bound
import QtQuick
import Zalos

ToggleItem {
    id: root
    kind: ToggleItem.CheckBox

    Accessible.role: Accessible.CheckBox
    Accessible.checked: root.checked
    Accessible.name: root.text
    Accessible.onToggleAction: root.click()
}

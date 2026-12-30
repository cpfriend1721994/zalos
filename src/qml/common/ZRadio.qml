pragma ComponentBehavior: Bound
import QtQuick
import Zalos

ToggleItem {
    id: root
    kind: ToggleItem.Radio

    Accessible.role: Accessible.RadioButton
    Accessible.checked: root.checked
    Accessible.onToggleAction: root.click()
}

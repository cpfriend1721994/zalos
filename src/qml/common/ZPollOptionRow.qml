pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

PollOptionItem {
    id: row
    Layout.fillWidth: true

    Accessible.role: row.mark === PollOptionItem.Radio ? Accessible.RadioButton : Accessible.CheckBox
    Accessible.name: row.text
    Accessible.checked: row.checked
    Accessible.onToggleAction: row.click()
}

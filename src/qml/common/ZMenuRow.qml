pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

MenuRowItem {
    id: row
    Layout.fillWidth: true
    Layout.preferredHeight: row.implicitHeight
    opacity: row.enabled ? 1.0 : 0.45

    Accessible.role: row.checkable ? Accessible.CheckBox : Accessible.MenuItem
    Accessible.name: row.label
    Accessible.checkable: row.checkable
    Accessible.checked: row.checked
    Accessible.onPressAction: row.triggered()
}

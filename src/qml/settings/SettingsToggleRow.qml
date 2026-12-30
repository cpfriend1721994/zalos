pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

SettingsRowItem {
    id: toggleRow
    property bool checked: false
    signal toggled(bool value)

    Layout.fillWidth: true
    trailingWidth: toggleSwitch.width + 12

    ZSwitch {
        id: toggleSwitch
        anchors.right: toggleRow.right
        anchors.rightMargin: Theme.dp(12)
        anchors.verticalCenter: toggleRow.verticalCenter
        checked: toggleRow.checked
        Accessible.name: toggleRow.title
        onToggled: function(value: bool): void { toggleRow.toggled(value); }
    }
}

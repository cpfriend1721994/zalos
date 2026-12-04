import QtQuick
import QtQuick.Templates as T
import Zalos

T.ScrollBar {
    id: control
    implicitWidth: Theme.dp(10)
    implicitHeight: Theme.dp(10)
    minimumSize: 0.04
    padding: Theme.dp(2)

    contentItem: Rectangle {
        implicitWidth: Theme.dp(6)
        implicitHeight: Theme.dp(6)
        radius: Math.min(width, height) / 2
        color: control.pressed ? ThemeManager.secondaryTextColor : ThemeManager.controlBorderColor
        opacity: control.policy === T.ScrollBar.AlwaysOn || control.active || control.hovered ? 1.0 : 0.0
        Behavior on opacity { NumberAnimation { duration: 150 } }
    }
}

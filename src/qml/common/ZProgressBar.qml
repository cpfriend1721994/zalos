pragma ComponentBehavior: Bound
import QtQuick
import Zalos

Item {
    id: control
    property real from: 0.0
    property real to: 1.0
    property real value: 0.0
    readonly property real position: control.to > control.from
        ? Math.max(0.0, Math.min(1.0, (control.value - control.from) / (control.to - control.from)))
        : 0.0
    readonly property real visualPosition: control.mirrored ? (1.0 - control.position) : control.position
    readonly property bool mirrored: false
    implicitWidth: Theme.dp(200)
    implicitHeight: Theme.dp(6)

    Rectangle {
        anchors.fill: control
        z: -1
        radius: height / 2
        color: ThemeManager.controlBorderColor
    }

    Item {
        id: fillArea
        anchors.fill: control
        Rectangle {
            width: control.visualPosition * fillArea.width
            height: fillArea.height
            radius: height / 2
            color: ThemeManager.accentColor
        }
    }
}

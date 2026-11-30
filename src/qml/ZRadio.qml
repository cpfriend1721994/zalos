import QtQuick
import Zalos

Item {
    id: root
    property bool checked: false
    signal clicked()

    implicitWidth: Theme.dp(24)
    implicitHeight: Theme.dp(24)

    Rectangle {
        anchors.centerIn: parent
        width: Theme.dp(18)
        height: Theme.dp(18)
        radius: width / 2
        color: "transparent"
        border.width: 1.5
        border.color: root.checked || (mouse.containsMouse && root.enabled) ? Theme.activeness : Theme.inactiveSubtle
        Rectangle {
            anchors.centerIn: parent
            visible: root.checked
            width: Theme.dp(10)
            height: Theme.dp(10)
            radius: width / 2
            color: Theme.activeness
        }
    }
    MouseArea {
        id: mouse
        anchors.fill: parent
        hoverEnabled: true
        enabled: root.enabled
        cursorShape: Qt.PointingHandCursor
        onClicked: root.clicked()
    }
    Accessible.role: Accessible.RadioButton
    Accessible.checked: checked
}

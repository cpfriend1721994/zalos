pragma ComponentBehavior: Bound
import QtQuick
import Zalos

Rectangle {
    id: root

    property real shade: 0.5
    signal dismissed()

    anchors.fill: parent
    color: "#000000"
    opacity: root.shade

    MouseArea {
        anchors.fill: root
        hoverEnabled: true
        onClicked: root.dismissed()
    }
}

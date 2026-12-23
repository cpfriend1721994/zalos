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
        acceptedButtons: Qt.AllButtons
        onWheel: function(wheel: WheelEvent): void { wheel.accepted = true; }
        onClicked: function(mouse: MouseEvent): void {
            if (mouse.button === Qt.LeftButton) root.dismissed();
        }
    }
}

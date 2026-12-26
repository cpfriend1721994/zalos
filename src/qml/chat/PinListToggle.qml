pragma ComponentBehavior: Bound
import QtQuick
import Zalos

Rectangle {
    id: pinToggle
    property string text: ""
    property bool expanded: false
    signal clicked()
    implicitWidth: pinToggleLabel.implicitWidth + 34
    implicitHeight: 26
    radius: 4
    border.color: ThemeManager.borderColor
    color: pinToggleMouse.containsMouse ? ThemeManager.hoverColor : ThemeManager.hoverClearColor

    ZText {
        id: pinToggleLabel
        anchors.left: pinToggle.left
        anchors.leftMargin: 10
        anchors.verticalCenter: pinToggle.verticalCenter
        text: pinToggle.text
        font.pixelSize: Theme.fontSmall
        font.weight: Font.Normal
    }
    ZIcon {
        anchors.right: pinToggle.right
        anchors.rightMargin: 6
        anchors.verticalCenter: pinToggle.verticalCenter
        name: "chevron_down"
        rotation: pinToggle.expanded ? 180 : 0
        size: 16
        color: ThemeManager.iconColor
    }
    MouseArea {
        id: pinToggleMouse
        anchors.fill: pinToggle
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: pinToggle.clicked()
    }
}

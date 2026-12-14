pragma ComponentBehavior: Bound
import QtQuick
import Zalos

Rectangle {
    id: actionButton
    required property string iconName
    required property string tipText
    required property bool reusing
    signal activated()

    width: Theme.dp(32)
    height: Theme.dp(32)
    radius: width / 2
    color: actionMouse.pressed ? ThemeManager.selectedColor :
           (actionMouse.containsMouse ? ThemeManager.hoverColor : ThemeManager.hoverClearColor)
    scale: actionMouse.pressed ? 0.92 : 1.0
    Behavior on scale { enabled: !actionButton.reusing; NumberAnimation { duration: 100 } }

    ZIcon {
        anchors.centerIn: parent
        name: actionButton.iconName
        size: 16
        color: ThemeManager.textColor
    }

    MouseArea {
        id: actionMouse
        anchors.fill: parent
        cursorShape: Qt.PointingHandCursor
        hoverEnabled: true
        onClicked: actionButton.activated()
        ZTip {
            shown: actionMouse.containsMouse
            openDelay: 350
            text: actionButton.tipText
        }
    }
}

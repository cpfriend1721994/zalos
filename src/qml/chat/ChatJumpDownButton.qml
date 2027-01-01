pragma ComponentBehavior: Bound
import QtQuick
import Zalos

Rectangle {
    id: root
    objectName: "jumpDownButton"
    property int newCount: 0
    property bool shown: false
    signal clicked()

    width: Theme.dp40
    height: Theme.dp40
    radius: Theme.dp20
    color: ThemeManager.buttonFillColor
    visible: root.opacity > 0
    opacity: root.shown ? 1.0 : 0.0
    scale: root.shown ? (mouse.pressed ? 0.92 : 1.0) : 0.6
    Behavior on opacity { NumberAnimation { duration: 160 * Theme.motion } }
    Behavior on scale { NumberAnimation { duration: 160 * Theme.motion; easing.type: Easing.OutBack } }

    Rectangle {
        objectName: "jumpDownGlow"
        anchors.fill: root
        radius: root.radius
        color: "#FFFFFF"
        opacity: mouse.containsMouse ? 0.18 : 0.0
        Behavior on opacity { NumberAnimation { duration: 120 * Theme.motion } }
    }

    ZIcon {
        anchors.centerIn: root
        name: "chevron_down"
        size: 18
        color: ThemeManager.buttonTextColor
    }

    ZBadge {
        count: root.newCount
        visible: root.newCount > 0
        anchors.horizontalCenter: root.horizontalCenter
        anchors.bottom: root.top
        anchors.bottomMargin: -Theme.dp8
    }

    MouseArea {
        id: mouse
        anchors.fill: root
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: root.clicked()
        ZLazyTip {
            host: mouse
            shown: mouse.containsMouse
            openDelay: 400
            text: I18n.t("Tin nhắn mới nhất", "Latest messages")
        }
    }
}

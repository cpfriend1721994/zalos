pragma ComponentBehavior: Bound
import QtQuick
import Zalos

Rectangle {
    id: root
    objectName: "jumpDownButton"
    property int newCount: 0
    property bool shown: false
    signal clicked()

    width: Theme.dp(40)
    height: Theme.dp(40)
    radius: Theme.dp(20)
    color: mouse.containsMouse || mouse.pressed ? ThemeManager.buttonHoverColor : ThemeManager.buttonFillColor
    Behavior on color { ColorAnimation { duration: 120 } }
    visible: root.opacity > 0
    opacity: root.shown ? 1.0 : 0.0
    scale: root.shown ? (mouse.pressed ? 0.92 : (mouse.containsMouse ? 1.08 : 1.0)) : 0.6
    Behavior on opacity { NumberAnimation { duration: 160 } }
    Behavior on scale { NumberAnimation { duration: 160; easing.type: Easing.OutBack } }

    ZIcon {
        anchors.centerIn: root
        name: "arrow_down"
        size: 18
        color: ThemeManager.buttonTextColor
    }

    Rectangle {
        id: countBadge
        visible: root.newCount > 0
        anchors.horizontalCenter: root.horizontalCenter
        anchors.bottom: root.top
        anchors.bottomMargin: -Theme.dp(8)
        height: Theme.dp(18)
        width: Math.max(Theme.dp(18), countText.implicitWidth + Theme.dp(10))
        radius: Theme.dp(9)
        color: Theme.badgeRed
        ZText {
            id: countText
            anchors.centerIn: countBadge
            text: root.newCount > 99 ? "99+" : TextUtils.numberText(root.newCount)
            color: "#FFFFFF"
            font.pixelSize: Theme.fontCaption
            font.weight: Font.DemiBold
        }
    }

    MouseArea {
        id: mouse
        anchors.fill: root
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: root.clicked()
        ZTip {
            shown: mouse.containsMouse
            openDelay: 400
            text: I18n.t("Tin nhắn mới nhất", "Latest messages")
        }
    }
}

import QtQuick
import Zalos

Rectangle {
    id: root
    property int newCount: 0
    property bool shown: false
    signal clicked()

    width: Theme.dp(38)
    height: Theme.dp(38)
    radius: Theme.dp(19)
    color: ThemeManager.surfaceColor
    border.color: ThemeManager.borderColor
    border.width: 1
    visible: opacity > 0
    opacity: shown ? 1.0 : 0.0
    scale: shown ? (mouse.pressed ? 0.92 : (mouse.containsMouse ? 1.08 : 1.0)) : 0.6
    Behavior on opacity { NumberAnimation { duration: 160 } }
    Behavior on scale { NumberAnimation { duration: 160; easing.type: Easing.OutBack } }

    ZIcon { anchors.centerIn: parent; name: "arrow_down"; size: 16; color: Theme.zaloBlue }

    Rectangle {
        visible: root.newCount > 0
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.top
        anchors.bottomMargin: -Theme.dp(8)
        height: Theme.dp(18)
        width: Math.max(Theme.dp(18), countText.implicitWidth + Theme.dp(10))
        radius: Theme.dp(9)
        color: Theme.badgeRed
        Text {
            textFormat: Text.PlainText
            id: countText
            anchors.centerIn: parent
            text: root.newCount > 99 ? "99+" : TextUtils.numberText(root.newCount)
            color: "#FFFFFF"
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontCaption
            font.weight: Font.DemiBold
        }
    }

    MouseArea {
        id: mouse
        anchors.fill: parent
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

pragma ComponentBehavior: Bound
import QtQuick
import Zalos

Item {
    id: buttons

    property bool hasDraft: false
    signal sendRequested()

    implicitWidth: Theme.dp(30)
    implicitHeight: Theme.dp(30)

    Rectangle {
        id: likeButton
        anchors.fill: parent
        visible: !buttons.hasDraft
        radius: Theme.dp(15)
        color: "transparent"
        scale: likeMouse.pressed ? 0.88 : (likeMouse.containsMouse ? 1.1 : 1.0)
        Behavior on scale { NumberAnimation { duration: 120; easing.type: Easing.OutBack } }

        Text {
            textFormat: Text.PlainText
            anchors.centerIn: parent
            text: ZaloClient.settings.defaultReactionEmoji
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontTitleLarge
            renderType: Text.NativeRendering
        }

        MouseArea {
            id: likeMouse
            anchors.fill: parent
            cursorShape: Qt.PointingHandCursor
            hoverEnabled: true
            onClicked: ZaloClient.sendMessage(ZaloClient.settings.defaultReactionEmoji)
            ZLazyTip {
                host: likeMouse
                shown: likeMouse.containsMouse
                openDelay: 350
                text: I18n.t("Gửi nhanh", "Quick send") + " " + ZaloClient.settings.defaultReactionEmoji
            }
        }
    }

    Rectangle {
        id: sendButton
        anchors.fill: parent
        visible: buttons.hasDraft
        radius: Theme.dp(15)
        color: "transparent"
        scale: sendMouse.pressed ? 0.88 : (sendMouse.containsMouse ? 1.1 : 1.0)
        Behavior on scale { NumberAnimation { duration: 120; easing.type: Easing.OutBack } }

        ZIcon {
            anchors.centerIn: parent
            name: "send"
            size: 20
            color: sendMouse.pressed ? Theme.zaloBlueHover : Theme.zaloBlue
        }

        MouseArea {
            id: sendMouse
            anchors.fill: parent
            cursorShape: Qt.PointingHandCursor
            hoverEnabled: true
            onClicked: buttons.sendRequested()
            ZLazyTip {
                host: sendMouse
                shown: sendMouse.containsMouse
                openDelay: 350
                text: I18n.t("Gửi tin nhắn", "Send message")
            }
        }
    }
}

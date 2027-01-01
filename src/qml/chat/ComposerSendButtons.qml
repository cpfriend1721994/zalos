pragma ComponentBehavior: Bound
import QtQuick
import Zalos

Item {
    id: buttons

    property bool hasDraft: false
    signal sendRequested()

    implicitWidth: Theme.dp30
    implicitHeight: Theme.dp30

    Rectangle {
        id: likeButton
        anchors.fill: parent
        visible: !buttons.hasDraft
        radius: Theme.dp(15)
        color: "transparent"
        scale: likeMouse.pressed ? 0.88 : (likeMouse.containsMouse ? 1.1 : 1.0)
        Behavior on scale { NumberAnimation { duration: 120 * Theme.motion; easing.type: Easing.OutBack } }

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

    ZIconButton {
        id: sendButton
        anchors.fill: parent
        visible: buttons.hasDraft
        activeFocusOnTab: false
        color: "transparent"
        hoverScale: 1.1
        pressedScale: 0.88
        iconName: "send"
        iconSize: 20
        iconColor: sendButton.pressed ? Theme.zaloBlueHover : Theme.zaloBlue
        tooltip: I18n.t("Gửi tin nhắn", "Send message")
        onClicked: buttons.sendRequested()
    }
}

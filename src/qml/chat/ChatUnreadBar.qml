pragma ComponentBehavior: Bound
import QtQuick
import Zalos

Item {
    id: unreadBar
    implicitHeight: visible ? Theme.dp(28) : 0

    Rectangle {
        antialiasing: true
        anchors.verticalCenter: unreadBar.verticalCenter
        width: unreadBar.width
        height: 1
        color: Theme.zaloBlue
        opacity: 0.35
    }
    Rectangle {
        anchors.centerIn: parent
        width: label.implicitWidth + Theme.dp(24)
        height: Theme.dp(22)
        radius: Theme.dp(11)
        color: Theme.zaloBlueLight
        ZText {
            id: label
            anchors.centerIn: parent
            text: I18n.t("Tin nhắn chưa đọc", "Unread messages")
            color: Theme.zaloBlueTonalText
            font.pixelSize: Theme.fontSmall
            font.weight: Font.DemiBold
        }
    }
}

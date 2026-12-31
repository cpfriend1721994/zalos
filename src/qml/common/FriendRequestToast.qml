pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Rectangle {
    id: friendToast
    required property real room
    property string senderName: ""
    property string requestMessage: ""
    signal closeRequested()

    function show(name: string, message: string): void {
        friendToast.senderName = name;
        friendToast.requestMessage = message;
        friendToastTimer.restart();
    }

    width: Math.min(friendToast.room, Theme.dp(360))
    height: friendToastRow.implicitHeight + Theme.dp(18)
    radius: Theme.radiusMedium
    color: ThemeManager.surfaceColor
    border.color: Theme.zaloBlue
    border.width: 1

    RowLayout {
        id: friendToastRow
        anchors.fill: friendToast
        anchors.leftMargin: Theme.dp(12)
        anchors.rightMargin: Theme.dp(10)
        spacing: Theme.dp(10)

        ZIcon {
            name: "user_add"
            size: 20
            color: Theme.zaloBlueTonalText
        }
        ColumnLayout {
            Layout.fillWidth: true
            spacing: Theme.dp(2)
            ZText {
                Layout.fillWidth: true
                text: friendToast.senderName !== ""
                      ? I18n.t("%1 đã gửi lời mời kết bạn", "%1 sent you a friend request").arg(friendToast.senderName)
                      : I18n.t("Có lời mời kết bạn mới", "New friend request")
                font.pixelSize: Theme.fontSmall
                font.weight: Font.DemiBold
                elide: Text.ElideRight
            }
            ZCaption {
                visible: friendToast.requestMessage !== ""
                Layout.fillWidth: true
                text: friendToast.requestMessage
                elide: Text.ElideRight
            }
        }
        ZButton {
            objectName: "friendToastViewButton"
            variant: "tonal"
            text: I18n.t("Xem", "View")
            onClicked: {
                ZaloClient.openFriendRequests();
                friendToast.closeRequested();
            }
        }
        ZIconButton {
            iconName: "close"
            width: Theme.dp(24)
            height: Theme.dp(24)
            iconSize: 14
            tooltip: I18n.t("Đóng", "Close")
            onClicked: friendToast.closeRequested()
        }
    }

    Timer {
        id: friendToastTimer
        interval: 6000
        onTriggered: friendToast.closeRequested()
    }
}

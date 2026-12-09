import QtQuick
import QtQuick.Layouts
import Zalos

Item {
    id: root

    ZModalScrim {
        shown: root.visible
        shade: 0.45
        fadeDuration: 150
    }

    Rectangle {
        anchors.centerIn: parent
        width: Math.min(root.width - Theme.dp(32), Theme.dp(420))
        implicitHeight: col.implicitHeight + Theme.dp(48)
        height: implicitHeight
        radius: Theme.dp(12)
        color: ThemeManager.surfaceColor
        border.color: ThemeManager.borderColor
        border.width: 1

        ColumnLayout {
            id: col
            anchors.fill: parent
            anchors.margins: Theme.dp(24)
            spacing: Theme.dp(14)

            Rectangle {
                Layout.alignment: Qt.AlignHCenter
                width: Theme.dp(56)
                height: Theme.dp(56)
                radius: Theme.dp(28)
                color: Theme.zaloBlueLight
                ZIcon { anchors.centerIn: parent; name: "refresh"; size: 28; color: Theme.zaloBlueTonalText }
            }
            Text {
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.Wrap
                text: I18n.t("Đồng bộ tin nhắn từ điện thoại?", "Sync your messages from your phone?")
                color: ThemeManager.textColor
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontTitle
                font.weight: Font.DemiBold
            }
            Text {
                textFormat: Text.PlainText
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.Wrap
                text: I18n.t("Máy tính này chưa có lịch sử trò chuyện cũ của bạn. Đồng bộ để chuyển tin nhắn từ Zalo trên điện thoại sang đây; điện thoại sẽ hỏi bạn xác nhận và tin nhắn được lưu trên máy này. Tính năng đang thử nghiệm và hỗ trợ cả điện thoại Android lẫn iPhone.",
                             "This computer doesn't have your older chats yet. Sync to transfer them from Zalo on your phone; your phone asks you to confirm and the messages are kept on this computer. This feature is still being tested and works with both Android phones and iPhones.")
                color: ThemeManager.secondaryTextColor
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontBody
                lineHeight: 1.2
            }
            RowLayout {
                Layout.fillWidth: true
                Layout.topMargin: 4
                spacing: 10
                ZButton {
                    Layout.fillWidth: true
                    variant: "secondary"
                    text: I18n.t("Để sau", "Later")
                    onClicked: ZaloClient.dismissSyncPrompt(false)
                }
                ZButton {
                    Layout.fillWidth: true
                    text: I18n.t("Đồng bộ ngay", "Sync now")
                    onClicked: ZaloClient.acceptSyncPrompt()
                }
            }
            Text {
                Layout.alignment: Qt.AlignHCenter
                text: I18n.t("Không hỏi lại", "Don't ask again")
                color: ThemeManager.secondaryTextColor
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSmall
                font.underline: neverMouse.containsMouse
                MouseArea {
                    id: neverMouse
                    anchors.fill: parent
                    anchors.margins: -6
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: ZaloClient.dismissSyncPrompt(true)
                }
            }
        }
    }
}

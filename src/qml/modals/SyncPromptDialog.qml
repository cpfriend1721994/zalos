pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ZModal {
    cardWidth: Theme.dp(420)
    showHeader: false
    contentMargins: Theme.dp(24)
    contentSpacing: Theme.dp(14)
    shade: 0.45

    ZIconBadge {
        Layout.alignment: Qt.AlignHCenter
        iconName: "refresh"
        iconSize: 28
        size: Theme.dp(56)
    }
    ZTitle {
        Layout.fillWidth: true
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.Wrap
        text: I18n.t("Đồng bộ tin nhắn từ điện thoại?", "Sync your messages from your phone?")
    }
    ZText {
        Layout.fillWidth: true
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.Wrap
        text: I18n.t("Máy tính này chưa có lịch sử trò chuyện cũ của bạn. Đồng bộ để chuyển tin nhắn từ Zalo trên điện thoại sang đây; điện thoại sẽ hỏi bạn xác nhận và tin nhắn được lưu trên máy này. Tính năng đang thử nghiệm và hỗ trợ cả điện thoại Android lẫn iPhone.",
                     "This computer doesn't have your older chats yet. Sync to transfer them from Zalo on your phone; your phone asks you to confirm and the messages are kept on this computer. This feature is still being tested and works with both Android phones and iPhones.")
        color: ThemeManager.secondaryTextColor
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
    ZLinkText {
        Layout.alignment: Qt.AlignHCenter
        text: I18n.t("Không hỏi lại", "Don't ask again")
        color: ThemeManager.secondaryTextColor
        hitMargin: 6
        onClicked: ZaloClient.dismissSyncPrompt(true)
    }
}

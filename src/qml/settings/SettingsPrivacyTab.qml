pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ColumnLayout {
    id: privacyTab
    spacing: 12
    readonly property string hideShortcut: ZaloClient.shortcuts.primaryText("privacy.antiPeeking") || "Ctrl+Shift+H"

    SettingsSectionTitle { text: I18n.t("Trên máy này", "On this computer") }

    SettingsGroupCard {
        objectName: "privacyLocalSwitches"

        SettingsToggleRow {
            grouped: true
            title: I18n.t("Ẩn trạng thái đang soạn tin", "Hide typing status")
            checked: ZaloClient.settings.blockTyping
            onToggled: function(value: bool): void { ZaloClient.settings.blockTyping = value; }
        }
        SettingsToggleRow {
            grouped: true
            title: I18n.t("Ẩn trạng thái đã nhận", "Hide delivered status")
            checked: ZaloClient.settings.blockDelivered
            onToggled: function(value: bool): void { ZaloClient.settings.blockDelivered = value; }
        }
        SettingsToggleRow {
            grouped: true
            title: I18n.t("Ẩn trạng thái đã xem", "Hide seen status")
            checked: ZaloClient.settings.blockSeen
            onToggled: function(value: bool): void { ZaloClient.settings.blockSeen = value; }
        }
        SettingsToggleRow {
            grouped: true
            title: I18n.t("Chống nhìn lén", "Anti-peeking")
            subtitle: I18n.t("Làm mờ tin nhắn, ẩn nội dung thông báo, bật tắt nhanh bằng %1",
                             "Blurs messages, hides notification previews, toggle with %1").arg(privacyTab.hideShortcut)
            checked: ZaloClient.settings.antiPeeking
            onToggled: function(value: bool): void { ZaloClient.settings.antiPeeking = value; }
        }
    }

    SettingsSectionTitle {
        Layout.topMargin: Theme.dp(8)
        text: I18n.t("Trên mọi thiết bị", "On all devices")
    }

    SettingsGroupCard {
        objectName: "privacyAccountSwitches"

        SettingsToggleRow {
            grouped: true
            title: I18n.t("Hiện trạng thái hoạt động", "Show active status")
            checked: ZaloClient.showOnlineStatus
            onToggled: function(value: bool): void { ZaloClient.setServerSetting("show_online_status", value ? 1 : 0); }
        }
        SettingsToggleRow {
            grouped: true
            title: I18n.t("Hiện trạng thái đã xem", "Show seen status")
            checked: ZaloClient.displaySeenStatus
            onToggled: function(value: bool): void { ZaloClient.setServerSetting("display_seen_status", value ? 1 : 0); }
        }
        SettingsToggleRow {
            grouped: true
            title: I18n.t("Nhận tin nhắn từ người lạ", "Receive messages from strangers")
            checked: ZaloClient.receiveStrangerMessage
            onToggled: function(value: bool): void { ZaloClient.setServerSetting("receive_message", value ? 1 : 2); }
        }
        SettingsToggleRow {
            grouped: true
            title: I18n.t("Nhận cuộc gọi từ người lạ", "Accept calls from strangers")
            checked: ZaloClient.acceptStrangerCall
            onToggled: function(value: bool): void { ZaloClient.setServerSetting("accept_stranger_call", value ? 3 : 2); }
        }
        SettingsToggleRow {
            grouped: true
            title: I18n.t("Hiện tôi trong gợi ý kết bạn", "Show me in friend suggestions")
            checked: ZaloClient.displayOnRecommendFriend
            onToggled: function(value: bool): void { ZaloClient.setServerSetting("display_on_recommend_friend", value ? 1 : 0); }
        }
        SettingsToggleRow {
            grouped: true
            title: I18n.t("Kết bạn qua số điện thoại", "Friend requests by phone number")
            checked: ZaloClient.addFriendViaPhone
            onToggled: function(value: bool): void { ZaloClient.setServerSetting("add_friend_via_phone", value ? 1 : 0); }
        }
        SettingsToggleRow {
            grouped: true
            title: I18n.t("Kết bạn qua mã QR", "Friend requests by QR code")
            checked: ZaloClient.addFriendViaQr
            onToggled: function(value: bool): void { ZaloClient.setServerSetting("add_friend_via_qr", value ? 1 : 0); }
        }
        SettingsToggleRow {
            grouped: true
            title: I18n.t("Kết bạn qua nhóm chung", "Friend requests by common groups")
            checked: ZaloClient.addFriendViaGroup
            onToggled: function(value: bool): void { ZaloClient.setServerSetting("add_friend_via_group", value ? 1 : 0); }
        }
    }
}

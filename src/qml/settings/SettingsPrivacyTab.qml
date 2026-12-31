pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ColumnLayout {
    id: privacyTab
    spacing: Theme.dp(8)
    readonly property string hideShortcut: ZaloClient.shortcuts.primaryText("privacy.antiPeeking") || "Ctrl+Shift+H"

    SettingsSectionTitle { text: I18n.t("Trên máy này", "On this computer") }

    SettingsGroupCard {
        objectName: "privacyLocalSwitches"

        SettingToggle { setting: "blockTypingToggle" }
        SettingToggle { setting: "blockDeliveredToggle" }
        SettingToggle { setting: "blockSeenToggle" }
        SettingToggle {
            setting: "antiPeekingToggle"
            subtitle: I18n.t("Làm mờ tin nhắn, ẩn nội dung thông báo, bật tắt nhanh bằng %1",
                             "Blurs messages, hides notification previews, toggle with %1").arg(privacyTab.hideShortcut)
        }
    }

    SettingsSectionTitle {
        Layout.topMargin: Theme.dp(12)
        text: I18n.t("Trên mọi thiết bị", "On all devices")
    }

    SettingsGroupCard {
        objectName: "privacyAccountSwitches"

        SettingToggle { setting: "showOnlineStatusToggle" }
        SettingToggle { setting: "displaySeenStatusToggle" }
        SettingToggle { setting: "receiveStrangerMessageToggle" }
        SettingToggle { setting: "acceptStrangerCallToggle" }
        SettingToggle { setting: "displayOnRecommendFriendToggle" }
        SettingToggle { setting: "addFriendViaPhoneToggle" }
        SettingToggle { setting: "addFriendViaQrToggle" }
        SettingToggle { setting: "addFriendViaGroupToggle" }
    }
}

pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ColumnLayout {
    spacing: 14

    SettingsSectionTitle {
        objectName: "settingsPageTitle"
        text: I18n.t("Hội thoại", "Conversations")
    }

    SettingsRow {
        objectName: "convLabelStyleRow"
        title: I18n.t("Hiển thị thẻ phân loại", "Show label tags")
        subtitle: I18n.t("Cách hiển thị thẻ phân loại trong danh sách hội thoại", "How labels appear in the chat list")

        Row {
            spacing: Theme.dp(6)

            SettingsSegmentedOption {
                objectName: "convLabelIconOption"
                width: Theme.dp(120)
                label: I18n.t("Biểu tượng", "Icon")
                selected: ZaloClient.settings.conversationLabelStyle === "icon"
                onChosen: ZaloClient.settings.conversationLabelStyle = "icon"
            }

            SettingsSegmentedOption {
                objectName: "convLabelPillOption"
                width: Theme.dp(120)
                label: I18n.t("Thẻ chữ", "Text tag")
                selected: ZaloClient.settings.conversationLabelStyle === "pill"
                onChosen: ZaloClient.settings.conversationLabelStyle = "pill"
            }
        }
    }

    SettingsRow {
        objectName: "splitPriorityInboxToggle"
        visible: ZaloClient.isLoggedIn
        title: I18n.t("Phân loại hộp thư Ưu tiên / Khác", "Split Priority & Other inbox")
        subtitle: I18n.t("Tách hội thoại ít quan trọng sang mục Khác (đồng bộ với điện thoại)",
                         "Separate lower-priority chats into Other (synced with phone)")

        ZSwitch {
            Layout.alignment: Qt.AlignRight | Qt.AlignVCenter
            checked: ZaloClient.splitPriorityInbox
            onToggled: function(v: bool): void { ZaloClient.splitPriorityInbox = v; }
        }
    }

    SettingsToggleRow {
        objectName: "hideStrangersToggle"
        title: I18n.t("Ẩn người lạ khỏi danh sách chính", "Hide strangers from the main list")
        subtitle: I18n.t("Ẩn người chưa kết bạn khỏi danh sách chính; vẫn thấy khi tìm kiếm hoặc lọc Người lạ",
                         "Keep non-friends out of the main list; still visible in search and Strangers filter")
        checked: ZaloClient.settings.hideStrangers
        onToggled: function(value: bool): void { ZaloClient.settings.hideStrangers = value; }
    }
    SettingsToggleRow {
        objectName: "openLastChatToggle"
        title: I18n.t("Mở hội thoại lần cuối khi vào ứng dụng", "Open the last chat when the app starts")
        subtitle: I18n.t("Vào thẳng hội thoại đang xem lần trước thay vì màn hình chào",
                         "Go straight to the chat you had open last instead of the welcome screen")
        checked: ZaloClient.settings.openLastChat
        onToggled: function(value: bool): void { ZaloClient.settings.openLastChat = value; }
    }
    SettingsToggleRow {
        objectName: "rememberScrollToggle"
        title: I18n.t("Nhớ vị trí đang đọc khi chuyển hội thoại", "Remember reading position when switching chats")
        subtitle: I18n.t("Mở lại đúng chỗ đang xem khi quay lại hội thoại, đến khi thoát ứng dụng",
                         "Reopen where you left off when you return to a chat, until you quit the app")
        checked: ZaloClient.settings.rememberScrollPosition
        onToggled: function(value: bool): void { ZaloClient.settings.rememberScrollPosition = value; }
    }
}

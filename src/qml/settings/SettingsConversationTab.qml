pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ColumnLayout {
    spacing: 14

    SettingsSectionTitle { text: I18n.t("Thanh hội thoại", "Conversation bar") }

    SettingsRow {
        objectName: "convLabelStyleRow"
        title: I18n.t("Hiển thị thẻ phân loại", "Show label tags")
        subtitle: I18n.t("Chọn cách hiển thị thẻ phân loại trong danh sách hội thoại", "Choose how labels appear in the chat list")

        Row {
            spacing: Theme.dp(6)

            SettingsSegmentedOption {
                objectName: "convLabelIconOption"
                width: Theme.dp(120)
                label: I18n.t("Biểu tượng", "Icon")
                selected: ZaloClient.conversationLabelStyle === "icon"
                onChosen: ZaloClient.conversationLabelStyle = "icon"
            }

            SettingsSegmentedOption {
                objectName: "convLabelPillOption"
                width: Theme.dp(120)
                label: I18n.t("Thẻ chữ", "Text tag")
                selected: ZaloClient.conversationLabelStyle === "pill"
                onChosen: ZaloClient.conversationLabelStyle = "pill"
            }
        }
    }

    SettingsRow {
        objectName: "splitPriorityInboxToggle"
        visible: ZaloClient.isLoggedIn
        title: I18n.t("Phân loại hộp thư Ưu tiên / Khác", "Split Priority & Other inbox")
        subtitle: I18n.t("Đồng bộ với điện thoại để tách các hội thoại ít quan trọng sang mục Khác",
                         "Syncs with your phone to separate lower-priority chats into Other")

        ZSwitch {
            Layout.alignment: Qt.AlignRight | Qt.AlignVCenter
            checked: ZaloClient.splitPriorityInbox
            onToggled: function(v: bool): void { ZaloClient.splitPriorityInbox = v; }
        }
    }

    SettingsToggleRow {
        objectName: "hideStrangersToggle"
        title: I18n.t("Ẩn người lạ khỏi danh sách chính", "Hide strangers from the main list")
        subtitle: I18n.t("Trò chuyện với người chưa kết bạn không hiện trong danh sách chính. Vẫn tìm thấy khi tìm kiếm và trong bộ lọc Người lạ",
                         "Chats with people you haven't added stay out of the main list. They still appear in search and the Strangers filter")
        checked: ZaloClient.hideStrangers
        onToggled: function(value: bool): void { ZaloClient.setHideStrangers(value); }
    }
}

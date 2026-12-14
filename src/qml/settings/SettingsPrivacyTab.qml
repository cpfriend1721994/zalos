pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ColumnLayout {
    id: privacyTab
    spacing: 12

    SettingsSectionTitle { text: I18n.t("Quyền riêng tư", "Privacy") }

    SettingsToggleRow {
        title: I18n.t("Ẩn trạng thái đang soạn tin", "Hide typing status")
        subtitle: I18n.t("Người khác sẽ không thấy “Đang soạn tin...” khi bạn gõ phím",
                         "Others won't see “typing...” while you type")
        checked: ZaloClient.blockTyping
        onToggled: function(value: bool): void { ZaloClient.blockTyping = value; }
    }

    SettingsToggleRow {
        title: I18n.t("Ẩn trạng thái đã nhận", "Hide delivered status")
        subtitle: I18n.t("Người gửi sẽ không biết tin nhắn đã đến máy bạn",
                         "Senders won't know their message reached you")
        checked: ZaloClient.blockDelivered
        onToggled: function(value: bool): void { ZaloClient.blockDelivered = value; }
    }

    SettingsToggleRow {
        title: I18n.t("Ẩn trạng thái đã xem", "Hide seen status")
        subtitle: I18n.t("Đọc tin nhắn mà không hiện “Đã xem” cho người gửi",
                         "Read messages without showing “Seen” to the sender")
        checked: ZaloClient.blockSeen
        onToggled: function(value: bool): void { ZaloClient.blockSeen = value; }
    }

    SettingsToggleRow {
        title: I18n.t("Chống nhìn lén", "Anti-peeking")
        readonly property string hideShortcut: ZaloClient.shortcuts.primaryText("privacy.antiPeeking") || "Ctrl+Shift+H"
        subtitle: I18n.t("Làm mờ tin nhắn cho tới khi rê chuột vào, ẩn nội dung trong thông báo. Bật/tắt nhanh: %1 hoặc menu biểu tượng ở khay hệ thống",
                         "Dims messages until hovered and hides notification content. Quick switch: %1 or the tray icon menu").arg(hideShortcut)
        checked: ZaloClient.antiPeeking
        onToggled: function(value: bool): void { ZaloClient.setAntiPeeking(value); }
    }

    SettingsToggleRow {
        title: I18n.t("Ẩn người lạ khỏi danh sách chính", "Hide strangers from the main list")
        subtitle: I18n.t("Trò chuyện với người chưa kết bạn không hiện trong danh sách chính. Vẫn tìm thấy khi tìm kiếm và trong bộ lọc Người lạ",
                         "Chats with people you haven't added stay out of the main list. They still appear in search and the Strangers filter")
        checked: ZaloClient.hideStrangers
        onToggled: function(value: bool): void { ZaloClient.setHideStrangers(value); }
    }

    SettingsSectionTitle { text: I18n.t("Quyền riêng tư (đồng bộ máy chủ)", "Privacy (synced with server)") }
    SettingsSectionHint {
        text: I18n.t("Các thiết lập này được lưu trên máy chủ Zalo và áp dụng cho mọi thiết bị của bạn.",
                     "These are stored on Zalo's servers and apply across all your devices.")
    }

    SettingsToggleRow {
        title: I18n.t("Hiển thị trạng thái hoạt động", "Show active status")
        subtitle: I18n.t("Cho bạn bè thấy khi bạn đang hoạt động", "Let friends see when you're active")
        checked: ZaloClient.showOnlineStatus
        onToggled: function(value: bool): void { ZaloClient.setServerSetting("show_online_status", value ? 1 : 0); }
    }
    SettingsToggleRow {
        title: I18n.t("Hiển thị trạng thái đã xem", "Show seen status")
        subtitle: I18n.t("Người gửi thấy “Đã xem” khi bạn đọc tin nhắn", "Senders see “Seen” when you read their message")
        checked: ZaloClient.displaySeenStatus
        onToggled: function(value: bool): void { ZaloClient.setServerSetting("display_seen_status", value ? 1 : 0); }
    }
    SettingsToggleRow {
        title: I18n.t("Nhận tin nhắn từ người lạ", "Receive messages from strangers")
        subtitle: I18n.t("Tắt để chỉ bạn bè mới nhắn được cho bạn", "Off: only friends can message you")
        checked: ZaloClient.receiveStrangerMessage
        onToggled: function(value: bool): void { ZaloClient.setServerSetting("receive_message", value ? 1 : 2); }
    }
    SettingsToggleRow {
        title: I18n.t("Nhận cuộc gọi từ người lạ", "Accept calls from strangers")
        subtitle: I18n.t("Tắt để chỉ bạn bè mới gọi được cho bạn", "Off: only friends can call you")
        checked: ZaloClient.acceptStrangerCall
        onToggled: function(value: bool): void { ZaloClient.setServerSetting("accept_stranger_call", value ? 3 : 2); }
    }
    SettingsToggleRow {
        title: I18n.t("Hiện tôi trong gợi ý kết bạn", "Show me in friend suggestions")
        checked: ZaloClient.displayOnRecommendFriend
        onToggled: function(value: bool): void { ZaloClient.setServerSetting("display_on_recommend_friend", value ? 1 : 0); }
    }
    SettingsToggleRow {
        title: I18n.t("Cho phép kết bạn qua số điện thoại", "Allow friend requests via phone number")
        checked: ZaloClient.addFriendViaPhone
        onToggled: function(value: bool): void { ZaloClient.setServerSetting("add_friend_via_phone", value ? 1 : 0); }
    }
    SettingsToggleRow {
        title: I18n.t("Cho phép kết bạn qua mã QR", "Allow friend requests via QR code")
        checked: ZaloClient.addFriendViaQr
        onToggled: function(value: bool): void { ZaloClient.setServerSetting("add_friend_via_qr", value ? 1 : 0); }
    }
    SettingsToggleRow {
        title: I18n.t("Cho phép kết bạn qua nhóm chung", "Allow friend requests via common groups")
        checked: ZaloClient.addFriendViaGroup
        onToggled: function(value: bool): void { ZaloClient.setServerSetting("add_friend_via_group", value ? 1 : 0); }
    }
}

pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Rectangle {
    id: bar
    objectName: "composerToolbar"
    property bool overflow: false
    property bool formattingActive: false
    property bool moreMenuOpen: false
    signal imageRequested()
    signal doodleRequested()
    signal fileRequested()
    signal reminderRequested()
    signal noteRequested()
    signal quickMessageRequested()
    signal formattingToggled()
    signal moreRequested(Item anchor)
    color: "transparent"

    component ComposerButton: ZIconButton {
        id: tool
        property bool active: false
        width: Theme.dp(28)
        height: Theme.dp(28)
        radius: Theme.dp(4)
        color: "transparent"
        pressedScale: 0.94
        iconColor: tool.active ? Theme.zaloBlue : (tool.pressed ? Theme.zaloBlueHover : (tool.hovered ? Theme.zaloBlue : ThemeManager.secondaryTextColor))
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: Theme.dp(6)
        anchors.rightMargin: Theme.dp(12)
        spacing: Theme.dp(6)

        ComposerButton {
            iconName: "image"
            tooltip: I18n.t("Gửi hình ảnh", "Send image")
            onClicked: bar.imageRequested()
        }

        ComposerButton {
            iconName: "clip"
            tooltip: I18n.t("Đính kèm tệp tin", "Attach file")
            onClicked: bar.fileRequested()
        }

        ComposerButton {
            visible: ZaloClient.currentConversationId !== "" && !bar.overflow
            iconName: "contact_card"
            tooltip: I18n.t("Gửi danh thiếp", "Send a contact card")
            onClicked: ZaloClient.openSendCardPicker()
        }

        ComposerButton {
            objectName: "composerBankButton"
            visible: ZaloClient.currentConversationId !== "" && !bar.overflow
            iconName: "bank"
            tooltip: I18n.t("Gửi thông tin chuyển khoản", "Send bank transfer details")
            onClicked: ZaloClient.ui.openBankAccounts("")
        }

        ComposerButton {
            objectName: "composerDoodleButton"
            iconName: "edit"
            tooltip: I18n.t("Vẽ hình", "Draw")
            onClicked: bar.doodleRequested()
        }

        ComposerButton {
            visible: ZaloClient.currentConversationIsGroup && !bar.overflow
            iconName: "poll"
            tooltip: I18n.t("Tạo cuộc bình chọn", "Create poll")
            onClicked: ZaloClient.ui.openCreatePollModal()
        }

        ComposerButton {
            objectName: "composerNoteButton"
            visible: ZaloClient.currentConversationIsGroup && !bar.overflow
            iconName: "file"
            tooltip: I18n.t("Tạo ghi chú", "Create note")
            onClicked: bar.noteRequested()
        }

        ComposerButton {
            id: tbUrgency
            objectName: "urgencyButton"
            visible: !bar.overflow
            iconName: "priority_high"
            iconColor: ZaloClient.composerUrgency === 2 ? Theme.badgeRed
                     : ZaloClient.composerUrgency === 1 ? Theme.warningColor
                     : (tbUrgency.hovered ? Theme.zaloBlue : ThemeManager.secondaryTextColor)
            tooltip: I18n.t("Đánh dấu tin Quan trọng / Khẩn cấp", "Mark as Important / Urgent")
            onClicked: ZaloClient.setComposerUrgency((ZaloClient.composerUrgency + 1) % 3)
        }

        ComposerButton {
            visible: !bar.overflow
            iconName: "reminder"
            tooltip: I18n.t("Hẹn giờ gửi tin nhắn", "Schedule message")
            onClicked: bar.reminderRequested()
        }

        ComposerButton {
            visible: !bar.overflow
            iconName: "quick_message"
            tooltip: I18n.t("Tin nhắn nhanh", "Quick message")
            onClicked: bar.quickMessageRequested()
        }

        ComposerButton {
            id: tbVoice
            objectName: "composerVoiceButton"
            iconName: ZaloClient.dictation.asText ? "speech_to_text" : "mic"
            opacity: ZaloClient.voiceRecorder.available ? 1.0 : 0.45
            readonly property string voiceShortcut: ZaloClient.shortcuts.primaryText("composer.voice")
            tooltip: ZaloClient.voiceRecorder.available
                ? I18n.t("Ghi âm", "Record voice") + (tbVoice.voiceShortcut !== "" ? " (" + tbVoice.voiceShortcut + ")" : "")
                : (ZaloClient.voiceRecorder.unavailableReason === "no_microphone"
                   ? I18n.t("Không tìm thấy micro", "No microphone found")
                   : (ZaloClient.voiceRecorder.unavailableReason === "no_multimedia"
                      ? I18n.t("Máy này chưa hỗ trợ ghi âm", "This device does not support voice recording")
                      : I18n.t("Chưa ghi âm được trên máy này", "Voice recording is not available on this device yet")))
            onClicked: ZaloClient.dictation.start()
        }

        ComposerButton {
            visible: !bar.overflow
            active: bar.formattingActive
            iconName: "format_text"
            tooltip: I18n.t("Định dạng tin nhắn", "Format message")
            onClicked: bar.formattingToggled()
        }

        ComposerButton {
            id: tbMore
            objectName: "composerMoreButton"
            visible: bar.overflow
            active: bar.moreMenuOpen
            iconName: "more_horiz"
            tooltip: I18n.t("Thêm công cụ", "More tools")
            onClicked: bar.moreRequested(tbMore)
        }

        Item { Layout.fillWidth: true }
    }
}

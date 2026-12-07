pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Rectangle {
    id: bar
    property bool overflow: false
    property bool emojiPickerOpen: false
    property int emojiPickerTab: 0
    property bool formattingActive: false
    property bool editorExpanded: false
    property bool moreMenuOpen: false
    signal emojiPickerRequested(int tab)
    signal imageRequested()
    signal fileRequested()
    signal mentionRequested()
    signal reminderRequested()
    signal quickMessageRequested()
    signal formattingToggled()
    signal expandToggled()
    signal moreRequested(Item anchor)
    signal screenshotMenuRequested(Item anchor)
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

    component PickerButton: ComposerButton {
        id: picker
        property int tab: 0
        property bool wasOpenOnPress: false
        active: bar.emojiPickerOpen && bar.emojiPickerTab === picker.tab
        onPressStarted: picker.wasOpenOnPress = picker.active
        onClicked: if (!picker.wasOpenOnPress) bar.emojiPickerRequested(picker.tab)
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: Theme.dp(12)
        anchors.rightMargin: Theme.dp(12)
        spacing: Theme.dp(6)

        PickerButton {
            objectName: "composerEmojiButton"
            tab: 0
            iconName: "sticker"
            tooltip: I18n.t("Biểu tượng cảm xúc", "Emoji")
        }

        PickerButton {
            objectName: "composerStickerButton"
            tab: 1
            iconName: "sticker_square"
            tooltip: I18n.t("Gửi sticker", "Send a sticker")
        }

        PickerButton {
            objectName: "composerGifButton"
            tab: 2
            iconName: "gif"
            tooltip: I18n.t("Gửi ảnh GIF", "Send a GIF")
        }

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
            id: tbSnip
            visible: !bar.overflow
            iconName: "snip"
            readonly property string snipShortcut: JsonField.str(ZaloClient.shortcuts.keys("app.screenshot"), "0") || "Ctrl+Alt+S"
            tooltip: I18n.t("Chụp ảnh màn hình (%1)", "Capture screenshot (%1)").arg(tbSnip.snipShortcut)
            onClicked: bar.screenshotMenuRequested(tbSnip)
        }

        ComposerButton {
            visible: ZaloClient.currentConversationIsGroup && !bar.overflow
            iconName: "mention"
            tooltip: I18n.t("Nhắc tên thành viên (@)", "Mention a member (@)")
            onClicked: bar.mentionRequested()
        }

        ComposerButton {
            visible: ZaloClient.currentConversationId.length > 0 && !bar.overflow
            iconName: "contact_card"
            tooltip: I18n.t("Gửi danh thiếp", "Send a contact card")
            onClicked: ZaloClient.openSendCardPicker()
        }

        ComposerButton {
            visible: ZaloClient.currentConversationIsGroup && !bar.overflow
            iconName: "poll"
            tooltip: I18n.t("Tạo cuộc bình chọn", "Create poll")
            onClicked: ZaloClient.ui.openCreatePollModal()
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
            iconName: "mic"
            opacity: ZaloClient.voiceRecorder.available ? 1.0 : 0.45
            readonly property string voiceShortcut: ZaloClient.shortcuts.primaryText("composer.voice")
            tooltip: ZaloClient.voiceRecorder.available
                ? I18n.t("Ghi âm tin nhắn thoại", "Record a voice message") + (tbVoice.voiceShortcut.length > 0 ? " (" + tbVoice.voiceShortcut + ")" : "")
                : (ZaloClient.voiceRecorder.unavailableReason === "no_microphone"
                   ? I18n.t("Không tìm thấy micro", "No microphone found")
                   : (ZaloClient.voiceRecorder.unavailableReason === "no_multimedia"
                      ? I18n.t("Máy này chưa hỗ trợ ghi âm", "This device does not support voice recording")
                      : I18n.t("Chưa ghi âm được trên máy này", "Voice recording is not available on this device yet")))
            onClicked: ZaloClient.voiceRecorder.start()
        }

        ComposerButton {
            visible: !bar.overflow
            active: bar.formattingActive
            iconName: "format_text"
            tooltip: I18n.t("Định dạng tin nhắn", "Format message")
            onClicked: bar.formattingToggled()
        }

        ComposerButton {
            id: tbUrgency
            objectName: "urgencyButton"
            visible: !bar.overflow
            iconName: "bell"
            iconColor: ZaloClient.composerUrgency === 2 ? Theme.badgeRed
                     : ZaloClient.composerUrgency === 1 ? "#F59E0B"
                     : (tbUrgency.hovered ? Theme.zaloBlue : ThemeManager.secondaryTextColor)
            tooltip: I18n.t("Đánh dấu tin Quan trọng / Khẩn cấp", "Mark as Important / Urgent")
            onClicked: ZaloClient.setComposerUrgency((ZaloClient.composerUrgency + 1) % 3)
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

        ComposerButton {
            visible: !bar.overflow
            iconName: bar.editorExpanded ? "collapse" : "expand"
            tooltip: bar.editorExpanded ? I18n.t("Thu gọn ô soạn thảo", "Collapse editor") : I18n.t("Mở rộng ô soạn thảo", "Expand editor")
            onClicked: bar.expandToggled()
        }
    }
}

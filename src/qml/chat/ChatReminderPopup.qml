pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ZPopup {
    id: reminderPopup
    required property Item host
    required property ZTextArea input
    readonly property real openedAt: TextUtils.nowMs()
    onAboutToShow: {
        scheduleContentInput.text = reminderPopup.input.text;
        ZaloClient.composer.beginMentionCopy(scheduleContentInput.text);
    }
    margins: Theme.dp8
    width: Math.min(Theme.dp(320), reminderPopup.host.width - Theme.dp24)
    height: Math.min(reminderCol.implicitHeight + Theme.dp24, Math.max(Theme.dp(180), reminderPopup.host.height - Theme.dp40))
    modal: true
    focus: true
    anchors.centerIn: parent
    background: ZSurface {
        border.color: ThemeManager.popupBorderColor
        radius: Theme.radiusMedium
    }

    function schedule(atMs: real): void {
        if (ZaloClient.scheduleMessage(scheduleContentInput.text, atMs)) {
            if (scheduleContentInput.text === reminderPopup.input.text) reminderPopup.input.text = "";
            scheduleContentInput.text = "";
            reminderPopup.close();
        }
    }

    contentItem: Flickable {
        id: reminderFlick
        clip: true
        contentWidth: width
        contentHeight: reminderCol.implicitHeight
        boundsBehavior: Flickable.StopAtBounds

        ColumnLayout {
            id: reminderCol
            width: reminderFlick.contentWidth
            spacing: 8

        ZText {
            text: I18n.t("Hẹn giờ gửi tin nhắn", "Schedule message")
            font.weight: Font.DemiBold
        }

        ZTextField {
            id: scheduleContentInput
            Layout.fillWidth: true
            onTextChanged: ZaloClient.composer.followMentionCopy(scheduleContentInput.text, scheduleContentInput.cursorPosition)
            placeholderText: I18n.t("Nội dung tin nhắn...", "Message...")
            font.pixelSize: Theme.fontSmall
            placeholderTextColor: ThemeManager.secondaryTextColor
        }

        ZCaption {
            text: I18n.t("Gửi lúc:", "Send at:")
        }

        GridLayout {
            Layout.fillWidth: true
            columns: 2
            columnSpacing: 6
            rowSpacing: 6

            Repeater {
                model: TextUtils.schedulePresets(reminderPopup.openedAt, I18n.currentLanguage === "en")
                delegate: ZTile {
                    id: schedPresetRow
                    required property string modelData
                    required property int index
                    Layout.fillWidth: true
                    Layout.preferredHeight: Theme.dp28
                    radius: Theme.dp4
                    enabled: !TextUtils.isBlank(scheduleContentInput.text)
                    opacity: enabled ? 1 : 0.5
                    color: ThemeManager.inputFillColor
                    hoverColor: ThemeManager.inputFillHoverColor
                    borderWidth: 1
                    fontPx: Theme.fontCaption
                    text: schedPresetRow.modelData
                    onClicked: {
                        const atMs = TextUtils.schedulePresetMs(schedPresetRow.index);
                        reminderPopup.schedule(atMs);
                    }
                }
            }
        }

        ZCaption {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: I18n.t("Tin nhắn được gửi từ máy này, nên Zalos cần đang mở và đăng nhập vào thời điểm đó.",
                         "The message is sent from this computer, so Zalos must be running and signed in at that time.")
        }
        }
    }
}

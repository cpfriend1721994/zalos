pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Templates as T
import QtQuick.Layouts
import Zalos

ZPopup {
    id: reminderPopup
    required property Item host
    required property ZTextArea input
    onAboutToShow: scheduleContentInput.text = reminderPopup.input.text
    margins: Theme.dp(8)
    width: Math.min(Theme.dp(320), reminderPopup.host.width - Theme.dp(24))
    height: Math.min(reminderCol.implicitHeight + Theme.dp(24), Math.max(Theme.dp(180), reminderPopup.host.height - Theme.dp(40)))
    padding: Theme.dp(12)
    modal: true
    focus: true
    closePolicy: T.Popup.CloseOnEscape | T.Popup.CloseOnPressOutside
    anchors.centerIn: parent
    background: Rectangle {
        color: ThemeManager.surfaceColor
        border.color: ThemeManager.borderColor
        border.width: 1
        radius: Theme.radiusMedium
    }

    function nextAt(hour: int): real {
        var d = new Date();
        d.setHours(hour, 0, 0, 0);
        if (d.getTime() <= TextUtils.nowMs() + 60000) d.setDate(d.getDate() + 1);
        return d.getTime();
    }

    function schedule(atMs: real): void {
        if (ZaloClient.scheduleMessage(scheduleContentInput.text, atMs)) {
            if ((TextUtils.trimmed(scheduleContentInput.text) as string) === (TextUtils.trimmed(reminderPopup.input.text) as string)) reminderPopup.input.text = "";
            scheduleContentInput.text = "";
            reminderPopup.close();
        }
    }

    ListModel {
        id: schedPresets
        ListElement { vi: "Sau 15 phút"; en: "In 15 minutes"; offset: 900000; hour: -1 }
        ListElement { vi: "Sau 1 giờ"; en: "In 1 hour"; offset: 3600000; hour: -1 }
        ListElement { vi: "18:00"; en: "6:00 PM"; offset: 0; hour: 18 }
        ListElement { vi: "08:00 sáng"; en: "8:00 AM"; offset: 0; hour: 8 }
    }

    contentItem: Flickable {
        clip: true
        contentWidth: width
        contentHeight: reminderCol.implicitHeight
        boundsBehavior: Flickable.StopAtBounds

        ColumnLayout {
            id: reminderCol
            width: parent.width
            spacing: 8

        Text {
            text: I18n.t("Hẹn giờ gửi tin nhắn", "Schedule message")
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontBody
            font.weight: Font.DemiBold
            color: ThemeManager.textColor
        }

        ZTextField {
            id: scheduleContentInput
            Layout.fillWidth: true
            placeholderText: I18n.t("Nội dung tin nhắn...", "Message...")
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontSmall
            color: ThemeManager.textColor
            placeholderTextColor: ThemeManager.secondaryTextColor
            background: Rectangle {
                color: ThemeManager.inputFillColor
                border.color: scheduleContentInput.activeFocus ? Theme.zaloBlue : ThemeManager.borderColor
                border.width: 1
                radius: 4
            }
        }

        Text {
            text: I18n.t("Gửi lúc:", "Send at:")
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontCaption
            color: ThemeManager.secondaryTextColor
        }

        GridLayout {
            Layout.fillWidth: true
            columns: 2
            columnSpacing: 6
            rowSpacing: 6

            Repeater {
                model: schedPresets
                delegate: Rectangle {
                    id: schedPresetRow
                    required property string vi
                    required property string en
                    required property real offset
                    required property int hour
                    Layout.fillWidth: true
                    Layout.preferredHeight: Theme.dp(28)
                    radius: Theme.dp(4)
                    enabled: !TextUtils.isBlank(scheduleContentInput.text)
                    opacity: enabled ? 1 : 0.5
                    color: schedMouse.containsMouse ? ThemeManager.inputFillHoverColor : ThemeManager.inputFillColor
                    border.color: ThemeManager.borderColor
                    border.width: 1

                    Text {
                        anchors.centerIn: parent
                        text: I18n.t(schedPresetRow.vi, schedPresetRow.en)
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontCaption
                        color: ThemeManager.textColor
                    }

                    MouseArea {
                        id: schedMouse
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: reminderPopup.schedule(schedPresetRow.hour >= 0 ? reminderPopup.nextAt(schedPresetRow.hour)
                                                                              : TextUtils.nowMs() + schedPresetRow.offset)
                    }
                }
            }
        }

        Text {
            textFormat: Text.PlainText
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: I18n.t("Tin nhắn được gửi từ máy này, nên Zalos cần đang mở và đăng nhập vào thời điểm đó.",
                         "The message is sent from this computer, so Zalos must be running and signed in at that time.")
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontCaption
            color: ThemeManager.secondaryTextColor
        }
        }
    }
}

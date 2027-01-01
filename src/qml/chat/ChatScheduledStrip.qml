pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ZSurface {
    border.width: 0
    id: scheduledStrip
    implicitHeight: schedCol.implicitHeight + 12
    component ActionLink: ZLinkText {
        color: Theme.zaloBlue
        font.underline: false
    }
    ColumnLayout {
        id: schedCol
        anchors.fill: scheduledStrip
        anchors.margins: 6
        anchors.leftMargin: 14
        spacing: 2
        Repeater {
            model: ZaloClient.scheduledMessages
            RowLayout {
                id: scheduledRow
                ScheduledMessageView {
                    id: schedView
                    source: scheduledRow.modelData
                }
                required property var modelData
                Layout.fillWidth: true
                spacing: 8
                ZIcon { name: "reminder"; size: 14; color: schedView.sendState === "failed" ? Theme.badgeRed : Theme.zaloBlue }
                ZText {
                    Layout.fillWidth: true
                    elide: Text.ElideRight
                    font.pixelSize: Theme.fontCaption
                    font.weight: Font.Normal
                    text: (schedView.sendState === "failed" ? I18n.t("Gửi lỗi · ", "Failed · ")
                           : schedView.sendState === "sending" ? I18n.t("Đang gửi · ", "Sending · ")
                           : schedView.sendState === "waiting" ? I18n.t("Đang chờ mạng · ", "Waiting for network · ") : "")
                          + TextUtils.formatLocalTime(schedView.sendAt, "HH:mm dd/MM") + " — " + schedView.text
                }
                ActionLink {
                    objectName: "retryScheduled"
                    visible: schedView.sendState === "failed"
                    text: I18n.t("Gửi lại", "Resend")
                    onClicked: ZaloClient.retryScheduledMessage(schedView.messageId)
                }
                ActionLink {
                    visible: schedView.sendState !== "sending"
                    text: I18n.t("Hủy", "Cancel")
                    onClicked: ZaloClient.cancelScheduledMessage(schedView.messageId)
                }
            }
        }
    }
}

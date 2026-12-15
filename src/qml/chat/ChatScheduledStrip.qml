pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Rectangle {
    id: scheduledStrip
    implicitHeight: schedCol.implicitHeight + 12
    color: ThemeManager.surfaceColor
    border.color: ThemeManager.borderColor
    border.width: 1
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
                    font.pixelSize: Theme.fontSmall
                    font.weight: Font.Normal
                    text: (schedView.sendState === "failed" ? I18n.t("Gửi lỗi · ", "Failed · ")
                           : schedView.sendState === "sending" ? I18n.t("Đang gửi · ", "Sending · ") : "")
                          + Qt.formatDateTime(new Date(schedView.sendAt), "HH:mm dd/MM") + " — " + schedView.text
                }
                ZText {
                    id: cancelScheduled
                    visible: schedView.sendState !== "sending"
                    text: I18n.t("Hủy", "Cancel")
                    font.pixelSize: Theme.fontSmall
                    color: Theme.zaloBlue
                    MouseArea {
                        anchors.fill: cancelScheduled
                        cursorShape: Qt.PointingHandCursor
                        onClicked: ZaloClient.cancelScheduledMessage(schedView.messageId)
                    }
                }
            }
        }
    }
}

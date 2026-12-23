pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Rectangle {
    id: transferStatus
    Layout.fillWidth: true
    Layout.preferredHeight: transferColumn.implicitHeight + Theme.dp(20)
    radius: Theme.radiusMedium
    color: ThemeManager.cardBackgroundColor

    ColumnLayout {
        id: transferColumn
        anchors.left: transferStatus.left
        anchors.right: transferStatus.right
        anchors.verticalCenter: transferStatus.verticalCenter
        anchors.leftMargin: Theme.dp(16)
        anchors.rightMargin: Theme.dp(12)
        spacing: Theme.dp(8)

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.dp(12)

            ZText {
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                text: ZaloClient.dataTransfer.statusText
                font.pixelSize: Theme.fontSmall
            }

            ZButton {
                visible: ZaloClient.dataTransfer.busy
                variant: "secondary"
                text: I18n.t("Hủy", "Cancel")
                onClicked: ZaloClient.dataTransfer.cancel()
            }
        }

        ZProgressBar {
            visible: ZaloClient.dataTransfer.busy
            Layout.fillWidth: true
            Layout.preferredHeight: 6
            value: ZaloClient.dataTransfer.progress
        }
    }
}

pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

SettingsGroupCard {
    leftPadding: Theme.dp(16)
    rightPadding: Theme.dp(12)
    verticalPadding: Theme.dp(10)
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

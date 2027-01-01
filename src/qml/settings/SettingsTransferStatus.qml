pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

SettingsGroupCard {
    leftPadding: Theme.dp16
    rightPadding: Theme.dp12
    verticalPadding: Theme.dp10
    spacing: Theme.dp8

    RowLayout {
        Layout.fillWidth: true
        spacing: Theme.dp12

        ZText {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: ZaloClient.dataTransfer.statusText
            font.pixelSize: Theme.fontCaption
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

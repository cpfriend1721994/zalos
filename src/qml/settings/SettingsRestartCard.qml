pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Rectangle {
    id: restartCard
    required property string message

    Layout.fillWidth: true
    implicitHeight: restartRow.implicitHeight + 16
    radius: Theme.radiusMedium
    color: Theme.zaloBlueLight
    border.color: Theme.zaloBlue
    border.width: 1

    RowLayout {
        id: restartRow
        anchors.left: restartCard.left
        anchors.right: restartCard.right
        anchors.verticalCenter: restartCard.verticalCenter
        anchors.margins: 12
        spacing: 10

        ZText {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            text: restartCard.message
            font.pixelSize: Theme.fontSmall
        }

        ZButton {
            variant: "primary"
            text: I18n.t("Khởi động lại ngay", "Restart now")
            onClicked: ZaloClient.restartApp()
        }
    }
}

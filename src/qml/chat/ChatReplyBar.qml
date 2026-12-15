pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Rectangle {
    id: replyBar
    signal jumpRequested()
    signal cancelRequested()
    implicitHeight: Theme.dp(48)
    color: ThemeManager.surfaceColor
    border.color: ThemeManager.borderColor
    border.width: 1
    RowLayout {
        anchors.fill: replyBar
        anchors.leftMargin: Theme.dp(14)
        anchors.rightMargin: Theme.dp(10)
        spacing: Theme.dp(10)
        Rectangle { Layout.preferredWidth: Theme.dp(3); Layout.fillHeight: true; Layout.topMargin: Theme.dp(8); Layout.bottomMargin: Theme.dp(8); color: Theme.zaloBlue }
        ZIcon { name: "reply"; size: 16; color: Theme.zaloBlue }
        Item {
            id: replyStage
            Layout.fillWidth: true
            Layout.fillHeight: true
            ColumnLayout {
                anchors.left: replyStage.left
                anchors.right: replyStage.right
                anchors.verticalCenter: replyStage.verticalCenter
                spacing: 1
                ZText {
                    Layout.fillWidth: true
                    elide: Text.ElideRight
                    font.pixelSize: Theme.fontSmall
                    font.weight: Font.DemiBold
                    text: I18n.t("Trả lời ", "Replying to ") + (ZaloClient.replyTarget.senderName || "")
                }
                ZText {
                    Layout.fillWidth: true
                    elide: Text.ElideRight
                    font.pixelSize: Theme.fontSmall
                    color: ThemeManager.secondaryTextColor
                    text: ZaloClient.replyTarget.text || ""
                }
            }
            MouseArea {
                anchors.fill: replyStage
                cursorShape: Qt.PointingHandCursor
                onClicked: replyBar.jumpRequested()
            }
        }
        ZIconButton {
            Layout.preferredWidth: Theme.dp(24)
            Layout.preferredHeight: Theme.dp(24)
            iconName: "close"
            iconSize: 14
            iconColor: ThemeManager.secondaryTextColor
            tooltip: I18n.t("Hủy trả lời", "Cancel reply")
            onClicked: replyBar.cancelRequested()
        }
    }
}

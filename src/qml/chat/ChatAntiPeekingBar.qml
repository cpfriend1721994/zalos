pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Rectangle {
    id: antiPeekingBar
    visible: ZaloClient.antiPeeking
    Layout.fillWidth: true
    implicitHeight: Theme.dp(32)
    color: Theme.zaloBlueLight
    RowLayout {
        anchors.fill: antiPeekingBar
        anchors.leftMargin: Theme.dp(16)
        anchors.rightMargin: Theme.dp(12)
        spacing: Theme.dp(8)
        ZIcon { name: "eye_off"; size: 16; color: Theme.zaloBlueTonalText }
        ZText {
            Layout.fillWidth: true
            readonly property string shortcutKey: ZaloClient.primaryShortcutKey("privacy.antiPeeking") || "Ctrl+Shift+H"
            text: I18n.t("Đang bật chống nhìn lén · rê chuột vào tin nhắn để xem (%1 để tắt)",
                         "Anti-peeking is on · hover a message to read it (%1 to turn off)").arg(shortcutKey)
            elide: Text.ElideRight
            font.pixelSize: Theme.fontSmall
            color: Theme.zaloBlueTonalText
        }
        ZText {
            text: I18n.t("Tắt", "Turn off")
            font.pixelSize: Theme.fontSmall
            font.weight: Font.DemiBold
            font.underline: offMouse.containsMouse
            color: Theme.zaloBlueTonalText
            MouseArea {
                id: offMouse
                anchors.fill: parent
                anchors.margins: -6
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onClicked: ZaloClient.setAntiPeeking(false)
            }
        }
    }
}

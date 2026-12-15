pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Rectangle {
    id: blockedBanner
    objectName: "blockedBanner"
    signal unblockRequested()
    implicitHeight: blockedRow.implicitHeight + 16
    color: ThemeManager.hoverColor

    RowLayout {
        id: blockedRow
        anchors.fill: blockedBanner
        anchors.leftMargin: 16
        anchors.rightMargin: 16
        spacing: 12
        ZIcon { name: "block"; size: 16; color: ThemeManager.secondaryTextColor }
        ZText {
            Layout.fillWidth: true
            text: I18n.t("Bạn đã chặn người này. Người này sẽ không thể trả lời tin nhắn của bạn",
                         "You blocked this person. They can't reply to your messages")
            wrapMode: Text.Wrap
        }
        ZButton {
            variant: "secondary"
            text: I18n.t("Bỏ chặn", "Unblock")
            onClicked: blockedBanner.unblockRequested()
        }
    }
}

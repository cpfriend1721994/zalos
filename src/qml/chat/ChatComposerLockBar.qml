pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Rectangle {
    id: composerLockBar
    objectName: "composerLockBar"
    required property string reason
    required property bool deletable
    signal deleteRequested()
    color: ThemeManager.surfaceColor

    Rectangle {
        anchors.left: composerLockBar.left
        anchors.right: composerLockBar.right
        anchors.top: composerLockBar.top
        height: 1
        color: ThemeManager.dividerColor
    }

    RowLayout {
        anchors.fill: composerLockBar
        anchors.leftMargin: 16
        anchors.rightMargin: 16
        spacing: 12
        ZIcon { name: "lock"; size: 16; color: ThemeManager.secondaryTextColor }
        ZText {
            Layout.fillWidth: true
            text: composerLockBar.reason
            wrapMode: Text.Wrap
            color: ThemeManager.secondaryTextColor
        }
        ZButton {
            visible: composerLockBar.deletable
            variant: "danger"
            text: I18n.t("Xóa trò chuyện", "Delete conversation")
            onClicked: composerLockBar.deleteRequested()
        }
    }
}

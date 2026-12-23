pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Rectangle {
    id: phoneSync
    readonly property int syncState: ZaloClient.mobileSyncState
    readonly property bool active: phoneSync.syncState >= 1 && phoneSync.syncState <= 3
    readonly property bool done: phoneSync.syncState === 4
    readonly property bool failed: phoneSync.syncState === 5
    readonly property bool cancellable: phoneSync.syncState === 1 || phoneSync.syncState === 2

    Layout.fillWidth: true
    implicitHeight: phoneColumn.implicitHeight + Theme.dp(32)
    radius: Theme.radiusLarge
    color: Theme.zaloBlueLight

    ColumnLayout {
        id: phoneColumn
        anchors.left: phoneSync.left
        anchors.right: phoneSync.right
        anchors.verticalCenter: phoneSync.verticalCenter
        anchors.leftMargin: Theme.dp(16)
        anchors.rightMargin: Theme.dp(16)
        spacing: Theme.dp(12)

        Flow {
            id: phoneHead
            Layout.fillWidth: true
            spacing: Theme.dp(14)
            readonly property bool buttonVisible: !phoneSync.active || phoneSync.cancellable
            readonly property real textSpace: phoneHead.width - phoneBadge.width - phoneHead.spacing
            readonly property bool sideBySide: phoneHead.buttonVisible
                && phoneHead.textSpace - phoneHead.spacing - phoneButton.implicitWidth >= Theme.dp(180)

            Rectangle {
                id: phoneBadge
                width: Theme.dp(48)
                height: Theme.dp(48)
                radius: width / 2
                color: phoneSync.done ? Theme.onlineGreen : (phoneSync.failed ? Theme.badgeRed : Theme.zaloBlue)

                ZIcon {
                    anchors.centerIn: parent
                    name: phoneSync.done ? "check" : (phoneSync.failed ? "priority_high" : "smartphone")
                    size: 24
                    color: Theme.textOnColor
                }
            }

            ColumnLayout {
                width: Math.max(0, phoneHead.sideBySide
                                ? phoneHead.textSpace - phoneHead.spacing - phoneButton.implicitWidth
                                : phoneHead.textSpace)
                height: Math.max(implicitHeight, phoneBadge.height)
                spacing: Theme.dp(2)

                Item { Layout.fillHeight: true }

                ZText {
                    objectName: "phoneSyncTitle"
                    Layout.fillWidth: true
                    text: phoneSync.done ? I18n.t("Đã đồng bộ từ điện thoại", "Synced from phone")
                        : (phoneSync.failed ? I18n.t("Đồng bộ chưa thành công", "Sync didn't complete")
                           : (phoneSync.active ? I18n.t("Đang đồng bộ…", "Syncing…")
                                               : I18n.t("Đồng bộ từ điện thoại", "Sync from phone")))
                    wrapMode: Text.WordWrap
                    font.pixelSize: Theme.fontSubtitle
                    font.weight: Font.DemiBold
                }

                ZText {
                    Layout.fillWidth: true
                    text: ZaloClient.mobileSyncStatus !== "" ? ZaloClient.mobileSyncStatus
                        : I18n.t("Đưa tin nhắn cũ sang máy này, chỉ cần xác nhận trên điện thoại",
                                 "Bring older messages to this computer, just confirm on your phone")
                    wrapMode: Text.WordWrap
                    font.pixelSize: Theme.fontSmall
                    color: ThemeManager.secondaryTextColor
                }

                Item { Layout.fillHeight: true }
            }

            Item {
                id: phoneButtonSlot
                visible: phoneHead.buttonVisible
                width: phoneHead.sideBySide ? phoneButton.implicitWidth : phoneHead.width
                height: phoneHead.sideBySide ? phoneBadge.height : phoneButton.height

                ZButton {
                    id: phoneButton
                    objectName: "phoneSyncButton"
                    width: phoneHead.sideBySide ? phoneButton.implicitWidth : phoneButtonSlot.width
                    anchors.verticalCenter: phoneButtonSlot.verticalCenter
                    variant: phoneSync.active || phoneSync.done ? "secondary" : "accent"
                    text: phoneSync.active ? I18n.t("Hủy", "Cancel")
                        : (phoneSync.done ? I18n.t("Đồng bộ lại", "Sync again")
                           : (phoneSync.failed ? I18n.t("Thử lại", "Retry") : I18n.t("Đồng bộ ngay", "Sync now")))
                    onClicked: {
                        if (phoneSync.active) ZaloClient.cancelMobileSync();
                        else ZaloClient.requestMobileSync();
                    }
                }
            }
        }

        ZProgressBar {
            visible: phoneSync.active
            Layout.fillWidth: true
            Layout.preferredHeight: Theme.dp(6)
            value: ZaloClient.mobileSyncProgress / 100.0
        }
    }
}

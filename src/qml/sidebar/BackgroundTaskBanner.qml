pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Rectangle {
    id: banner
    objectName: "backgroundTaskBanner"
    readonly property int phoneState: ZaloClient.mobileSyncState
    readonly property bool phoneActive: banner.phoneState >= 1 && banner.phoneState <= 3
    readonly property bool transferActive: ZaloClient.dataTransfer.busy
    readonly property real fraction: banner.phoneActive ? ZaloClient.mobileSyncProgress / 100.0 : ZaloClient.dataTransfer.progress
    readonly property bool waiting: banner.phoneActive && banner.phoneState !== 3
    readonly property int percent: Math.round(Math.max(0, Math.min(1, banner.fraction)) * 100)

    visible: banner.phoneActive || banner.transferActive
    implicitHeight: bannerCol.implicitHeight + Theme.dp(16)
    radius: Theme.dp(8)
    color: bannerMouse.containsMouse ? ThemeManager.hoverColor : ThemeManager.cardBackgroundColor

    Accessible.role: Accessible.Button
    Accessible.name: bannerTitle.text

    ColumnLayout {
        id: bannerCol
        anchors.left: banner.left
        anchors.right: banner.right
        anchors.verticalCenter: banner.verticalCenter
        anchors.leftMargin: Theme.dp(12)
        anchors.rightMargin: Theme.dp(12)
        spacing: Theme.dp(6)

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.dp(8)

            ZBusyIndicator {
                Layout.preferredWidth: Theme.dp(16)
                Layout.preferredHeight: Theme.dp(16)
                running: banner.visible && UiWindow.showing
            }

            ZText {
                id: bannerTitle
                objectName: "backgroundTaskTitle"
                Layout.fillWidth: true
                elide: Text.ElideRight
                font.pixelSize: Theme.fontSmall
                font.weight: Font.DemiBold
                text: banner.phoneActive
                      ? (banner.phoneState === 1
                         ? I18n.t("Hãy xác nhận đồng bộ trên điện thoại", "Confirm the sync on your phone")
                         : (banner.phoneState === 2
                            ? I18n.t("Điện thoại đang chuẩn bị tin nhắn", "Your phone is preparing messages")
                            : I18n.t("Đang đồng bộ từ điện thoại", "Syncing from phone")))
                      : (ZaloClient.dataTransfer.exporting
                         ? I18n.t("Đang xuất dữ liệu", "Exporting data")
                         : I18n.t("Đang nhập dữ liệu", "Importing data"))
            }

            ZText {
                objectName: "backgroundTaskPercent"
                visible: !banner.waiting
                text: banner.percent + "%"
                font.pixelSize: Theme.fontSmall
                color: ThemeManager.secondaryTextColor
            }
        }

        ZProgressBar {
            objectName: "backgroundTaskProgress"
            visible: !banner.waiting
            Layout.fillWidth: true
            Layout.preferredHeight: Theme.dp(4)
            value: Math.max(0.02, banner.fraction)
        }

        ZText {
            Layout.fillWidth: true
            elide: Text.ElideRight
            text: I18n.t("Bạn vẫn dùng Zalos bình thường được. Bấm để xem chi tiết.",
                         "You can keep using Zalos. Click for details.")
            font.pixelSize: Theme.fontCaption
            color: ThemeManager.secondaryTextColor
        }
    }

    MouseArea {
        id: bannerMouse
        anchors.fill: banner
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: ZaloClient.openSettings(banner.phoneActive ? "sync" : "sync:backup")
    }
}

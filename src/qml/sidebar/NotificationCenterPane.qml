pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Rectangle {
    id: root

    readonly property list<string> filterKeys: ["reminder", "friendRequest", "missedCall", "reaction"]
    signal closeRequested()

    objectName: "notificationCenterPane"
    color: ThemeManager.surfaceColor

    function labelFor(key: string): string {
        if (key === "reminder") return I18n.t("Nhắc hẹn", "Reminders");
        if (key === "friendRequest") return I18n.t("Lời mời", "Friend requests");
        if (key === "missedCall") return I18n.t("Cuộc gọi nhỡ", "Missed calls");
        return I18n.t("Biểu cảm", "Reaction");
    }

    function kindLabel(kind: string): string {
        if (kind === "reminder") return I18n.t("Nhắc hẹn", "Reminder");
        if (kind === "friendRequest") return I18n.t("Lời mời kết bạn", "Friend request");
        if (kind === "missedCall") return I18n.t("Cuộc gọi nhỡ", "Missed call");
        if (kind === "reaction") return I18n.t("Biểu cảm", "Reaction");
        return I18n.t("Thông báo", "Notification");
    }

    function openItem(index: int): void {
        ZaloClient.notificationCenter.activate(index);
        root.closeRequested();
    }

    Component.onCompleted: ZaloClient.notificationCenter.refresh()
    onVisibleChanged: {
        if (root.visible) ZaloClient.notificationCenter.refresh();
    }

    MouseArea {
        anchors.fill: parent
        hoverEnabled: true
        acceptedButtons: Qt.AllButtons
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        RowLayout {
            Layout.fillWidth: true
            Layout.preferredHeight: Theme.dp(56)
            Layout.leftMargin: Theme.dp(12)
            Layout.rightMargin: Theme.dp(12)
            spacing: Theme.dp(8)

            ZIconButton {
                objectName: "notificationCenterBack"
                iconName: "arrow_left"
                iconSize: 18
                tooltip: I18n.t("Quay lại", "Back")
                onClicked: root.closeRequested()
            }

            ZTitle {
                Layout.fillWidth: true
                text: I18n.t("Thông báo", "Notifications")
                elide: Text.ElideRight
            }

            ZButton {
                objectName: "notificationMarkAllSeen"
                variant: "tonal"
                implicitHeight: Theme.dp(28)
                text: I18n.t("Đã xem tất cả", "Mark all as seen")
                enabled: ZaloClient.notificationCenter.unseenCount > 0
                onClicked: ZaloClient.notificationCenter.markAllSeen()
            }
        }

        TabStrip {
            objectName: "notificationTabBar"
            Layout.fillWidth: true
            Layout.preferredHeight: Theme.dp(36)
            Layout.leftMargin: Theme.dp(12)
            Layout.rightMargin: Theme.dp(12)
            spacing: Theme.dp(8) * 2 + 1

            Repeater {
                model: root.filterKeys

                LayerTab {
                    id: filterTab
                    required property string modelData
                    required property int index
                    objectName: "notificationTab_" + filterTab.modelData
                    divided: filterTab.index > 0
                    title: root.labelFor(filterTab.modelData)
                    selected: ZaloClient.notificationCenter.filter === filterTab.modelData
                    onClicked: ZaloClient.notificationCenter.toggleFilter(filterTab.modelData)
                }
            }
        }

        Item {
            id: listArea
            Layout.fillWidth: true
            Layout.fillHeight: true

            ZKeyList {
                id: centerList
                objectName: "notificationCenterList"
                anchors.fill: parent
                anchors.leftMargin: Theme.dp(8)
                anchors.rightMargin: Theme.dp(8)
                anchors.topMargin: Theme.dp(4)
                anchors.bottomMargin: Theme.dp(4)
                clip: true
                reuseItems: true
                spacing: 0
                visible: ZaloClient.notificationCenter.count > 0
                model: ZaloClient.notificationCenter
                ZScroll.vertical: ZScrollBar { policy: ZScroll.AsNeeded }
                onActivated: function(index: int) { if (index >= 0) root.openItem(index); }

                delegate: TileRowItem {
                    id: itemCard
                    required property string kind
                    required property string title
                    required property string subtitle
                    required property real time
                    required property int index
                    required icon
                    required seen

                    width: centerList.width
                    height: Theme.dp(72)
                    overline: root.kindLabel(itemCard.kind)
                    headline: itemCard.title
                    detail: itemCard.subtitle
                    timeText: TextUtils.dateLabel(itemCard.time, I18n.currentLanguage === "en")
                    onClicked: root.openItem(itemCard.index)
                }
            }

            ZText {
                objectName: "notificationCenterEmpty"
                anchors.horizontalCenter: listArea.horizontalCenter
                anchors.verticalCenter: listArea.verticalCenter
                width: listArea.width - Theme.dp(48)
                visible: ZaloClient.notificationCenter.count === 0
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
                text: I18n.t("Chưa có thông báo nào", "No notifications yet")
                font.pixelSize: Theme.fontBody
                color: ThemeManager.secondaryTextColor
            }
        }

        ZCaption {
            objectName: "notificationCenterHint"
            Layout.fillWidth: true
            Layout.leftMargin: Theme.dp(16)
            Layout.rightMargin: Theme.dp(16)
            Layout.bottomMargin: Theme.dp(10)
            wrapMode: Text.WordWrap
            text: I18n.t("Nhắc hẹn chỉ hiện với cuộc trò chuyện đang mở. Trạng thái đã xem được lưu trên máy này.",
                         "Reminders show only for the open chat. Seen status is saved on this computer.")
        }
    }
}

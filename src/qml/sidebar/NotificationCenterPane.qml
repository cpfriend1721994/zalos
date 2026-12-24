pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import Zalos

Rectangle {
    id: root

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

    component LayerDivider: Item {
        width: 1
        height: tabRow.height

        Rectangle {
            antialiasing: true
            anchors.centerIn: parent
            width: 1
            height: Theme.dp(12)
            color: ThemeManager.borderColor
            opacity: 0.85
        }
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

            ZText {
                Layout.fillWidth: true
                text: I18n.t("Thông báo", "Notifications")
                font.pixelSize: Theme.fontTitle
                font.weight: Font.DemiBold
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

        Flickable {
            id: tabFlick
            objectName: "notificationTabBar"
            Layout.fillWidth: true
            Layout.preferredHeight: Theme.dp(36)
            Layout.leftMargin: Theme.dp(12)
            Layout.rightMargin: Theme.dp(12)
            clip: true
            contentWidth: tabRow.implicitWidth
            contentHeight: height
            flickableDirection: Flickable.HorizontalFlick
            boundsBehavior: Flickable.StopAtBounds
            interactive: contentWidth > width

            Row {
                id: tabRow
                height: tabFlick.height
                spacing: Theme.dp(8)

                LayerTab {
                    objectName: "notificationTab_reminder"
                    title: root.labelFor("reminder")
                    selected: ZaloClient.notificationCenter.filter === "reminder"
                    onClicked: ZaloClient.notificationCenter.toggleFilter("reminder")
                }

                LayerDivider {}

                LayerTab {
                    objectName: "notificationTab_friendRequest"
                    title: root.labelFor("friendRequest")
                    selected: ZaloClient.notificationCenter.filter === "friendRequest"
                    onClicked: ZaloClient.notificationCenter.toggleFilter("friendRequest")
                }

                LayerDivider {}

                LayerTab {
                    objectName: "notificationTab_missedCall"
                    title: root.labelFor("missedCall")
                    selected: ZaloClient.notificationCenter.filter === "missedCall"
                    onClicked: ZaloClient.notificationCenter.toggleFilter("missedCall")
                }

                LayerDivider {}

                LayerTab {
                    objectName: "notificationTab_reaction"
                    title: root.labelFor("reaction")
                    selected: ZaloClient.notificationCenter.filter === "reaction"
                    onClicked: ZaloClient.notificationCenter.toggleFilter("reaction")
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
                T.ScrollBar.vertical: ZScrollBar { policy: T.ScrollBar.AsNeeded }
                onActivated: function(index: int) { if (index >= 0) root.openItem(index); }

                delegate: Rectangle {
                    id: itemCard
                    required property string kind
                    required property string icon
                    required property string title
                    required property string subtitle
                    required property real time
                    required property bool seen
                    required property int index

                    width: centerList.width
                    height: Theme.dp(72)
                    radius: Theme.radiusMedium
                    color: itemMouse.containsMouse ? ThemeManager.hoverColor : ThemeManager.hoverClearColor

                    MouseArea {
                        id: itemMouse
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: root.openItem(itemCard.index)
                    }

                    Rectangle {
                        id: kindCircle
                        anchors.left: itemCard.left
                        anchors.leftMargin: Theme.dp(12)
                        anchors.verticalCenter: itemCard.verticalCenter
                        width: Theme.dp(48)
                        height: Theme.dp(48)
                        radius: width / 2
                        color: Theme.zaloBlueLight

                        ZIcon {
                            anchors.centerIn: parent
                            name: itemCard.icon
                            size: 20
                            color: Theme.zaloBlue
                        }
                    }

                    ColumnLayout {
                        anchors.left: kindCircle.right
                        anchors.right: timeLabel.visible ? timeLabel.left : itemCard.right
                        anchors.verticalCenter: itemCard.verticalCenter
                        anchors.leftMargin: Theme.dp(12)
                        anchors.rightMargin: timeLabel.visible ? Theme.dp(8) : Theme.dp(26)
                        spacing: Theme.dp(2)

                        ZText {
                            Layout.fillWidth: true
                            text: root.kindLabel(itemCard.kind)
                            font.pixelSize: Theme.fontCaption
                            color: ThemeManager.secondaryTextColor
                            elide: Text.ElideRight
                        }

                        ZText {
                            Layout.fillWidth: true
                            text: itemCard.title
                            font.pixelSize: Theme.fontBody
                            font.weight: itemCard.seen ? Font.Normal : Font.DemiBold
                            elide: Text.ElideRight
                        }

                        ZText {
                            Layout.fillWidth: true
                            text: itemCard.subtitle
                            font.pixelSize: Theme.fontCaption
                            color: ThemeManager.secondaryTextColor
                            elide: Text.ElideRight
                        }
                    }

                    ZText {
                        id: timeLabel
                        visible: itemCard.time > 0
                        anchors.right: itemCard.right
                        anchors.rightMargin: Theme.dp(12)
                        anchors.top: itemCard.top
                        anchors.topMargin: Theme.dp(14)
                        text: TextUtils.dateLabel(itemCard.time, I18n.currentLanguage === "en")
                        font.pixelSize: Theme.fontTiny
                        color: ThemeManager.secondaryTextColor
                    }

                    Rectangle {
                        visible: !itemCard.seen
                        anchors.right: itemCard.right
                        anchors.rightMargin: Theme.dp(14)
                        anchors.bottom: itemCard.bottom
                        anchors.bottomMargin: Theme.dp(14)
                        width: Theme.dp(8)
                        height: Theme.dp(8)
                        radius: width / 2
                        color: Theme.zaloBlue
                    }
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

        ZText {
            objectName: "notificationCenterHint"
            Layout.fillWidth: true
            Layout.leftMargin: Theme.dp(16)
            Layout.rightMargin: Theme.dp(16)
            Layout.bottomMargin: Theme.dp(10)
            wrapMode: Text.WordWrap
            text: I18n.t("Nhắc hẹn chỉ hiện với cuộc trò chuyện đang mở. Trạng thái đã xem được lưu trên máy này.",
                         "Reminders show only for the open chat. Seen status is saved on this computer.")
            font.pixelSize: Theme.fontCaption
            color: ThemeManager.secondaryTextColor
        }
    }
}

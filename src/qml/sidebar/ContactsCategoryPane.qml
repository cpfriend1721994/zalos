pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Item {
    id: pane

    required property bool compact
    required property string activeCategory

    implicitWidth: pane.compact ? (compactLoader.item ? (compactLoader.item as Item).implicitWidth : 0) : Theme.dp(260)
    implicitHeight: pane.compact ? (compactLoader.item ? (compactLoader.item as Item).implicitHeight : 0) : (railLoader.item ? (railLoader.item as Item).implicitHeight : 0)

    component CategoryItem: Rectangle {
        id: cat
        objectName: "contactCategory_" + cat.key
        property string key: ""
        property string icon: ""
        property string label: ""
        property int count: 0
        property bool highlightBadge: false
        readonly property bool selected: pane.activeCategory === cat.key

        Layout.fillWidth: true
        implicitHeight: Math.max(Theme.dp(48), categoryRow.implicitHeight + Theme.dp(12))
        color: ThemeManager.hoverClearColor

        Rectangle {
            anchors.fill: parent
            color: ThemeManager.hoverColor
            opacity: catMouse.containsMouse && !cat.selected ? 1 : 0
            visible: opacity > 0
            Behavior on opacity { NumberAnimation { duration: 140 } }
        }
        Rectangle {
            anchors.fill: parent
            color: ThemeManager.selectedColor
            opacity: cat.selected ? 1 : 0
            visible: opacity > 0
            Behavior on opacity { NumberAnimation { duration: 140 } }
        }

        RowLayout {
            id: categoryRow
            anchors.left: cat.left
            anchors.right: cat.right
            anchors.verticalCenter: cat.verticalCenter
            anchors.leftMargin: Theme.dp(20)
            anchors.rightMargin: Theme.dp(20)
            spacing: Theme.dp(12)

            ZIcon {
                name: cat.icon
                size: 20
                color: cat.selected ? Theme.zaloBlue : ThemeManager.secondaryTextColor
            }
            ZText {
                Layout.fillWidth: true
                text: cat.label
                wrapMode: Text.WordWrap
                font.pixelSize: Theme.fontBodyLarge
                font.weight: cat.selected ? Font.DemiBold : Font.Normal
                color: cat.selected ? Theme.zaloBlue : ThemeManager.textColor
            }
            ZText {
                objectName: "catCountText_" + cat.key
                text: cat.count
                visible: cat.count > 0 && !cat.highlightBadge
                font.pixelSize: Theme.fontSmall
                color: ThemeManager.secondaryTextColor
            }
            ZBadge {
                objectName: "catBadge_" + cat.key
                count: cat.count
                visible: cat.count > 0 && cat.highlightBadge
                size: 20
                fontPixelSize: Theme.fontSmall
                fontWeight: Font.Bold
            }
        }

        MouseArea {
            id: catMouse
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: {
                ZaloClient.contactModel.setCategoryFilter(cat.selected ? "friends" : cat.key);
                if (cat.key === "invites") {
                    ZaloClient.friendRequests.markSeen();
                    ZaloClient.friendRequests.refresh();
                }
            }
        }
    }

    Loader {
        id: railLoader
        active: !pane.compact
        visible: active
        anchors.fill: parent
        sourceComponent: Rectangle {
            id: railBg
            color: ThemeManager.surfaceColor

            ColumnLayout {
                id: railColumn
                anchors.fill: parent
                spacing: 0

            RowLayout {
                Layout.fillWidth: true
                Layout.preferredHeight: Theme.dp(56)
                Layout.leftMargin: Theme.dp(16)
                Layout.rightMargin: Theme.dp(12)
                spacing: Theme.dp(4)

                ZSearchField {
                    Layout.fillWidth: true
                    Layout.preferredHeight: Theme.dp(36)
                    cornerRadius: Theme.dp(8)
                    fillColor: ThemeManager.pinnedColor
                    focusFillColor: ThemeManager.surfaceColor
                    idleBorderColor: "transparent"
                    iconSize: 16
                    iconGap: Theme.dp(6)
                    font.pixelSize: Theme.fontBody
                    placeholderText: I18n.t("Tìm kiếm", "Search")
                    placeholderTextColor: ThemeManager.secondaryTextColor
                    placeholderOnFocus: false
                    onSearchRequested: function(query: string): void { ZaloClient.contactModel.setSearchFilter(query); }
                }

                ZIconButton {
                    iconName: "user_add"
                    iconSize: 20
                    tooltip: I18n.t("Thêm bạn", "Add friend")
                    tooltipDelay: 0
                    pressTint: false
                    hoverScale: 1.08
                    fadeDuration: 140
                    onClicked: ZaloClient.ui.openAddFriend()
                }
            }

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 0

                CategoryItem {
                    key: "friends"
                    icon: "user"
                    label: I18n.t("Bạn bè", "Friends")
                    count: ZaloClient.contactModel.friendCount
                }
                CategoryItem {
                    key: "groups"
                    icon: "group"
                    label: I18n.t("Nhóm và cộng đồng", "Groups and communities")
                    count: ZaloClient.contactModel.groupCount
                }
                CategoryItem {
                    key: "oa"
                    icon: "briefcase"
                    label: I18n.t("Tài khoản OA", "Official accounts")
                    count: ZaloClient.contactModel.oaCount
                }
                CategoryItem {
                    key: "strangers"
                    icon: "person_search"
                    label: I18n.t("Người lạ", "Strangers")
                    count: ZaloClient.contactModel.strangerCount
                }
                CategoryItem {
                    key: "deleted"
                    icon: "trash"
                    label: I18n.t("Tài khoản đã xóa", "Deleted accounts")
                    count: ZaloClient.contactModel.deletedCount
                }
                CategoryItem {
                    key: "invites"
                    icon: "user_check"
                    label: I18n.t("Lời mời kết bạn", "Friend requests")
                    count: ZaloClient.contactModel.inviteCount
                    highlightBadge: ZaloClient.friendRequests.unreadCount > 0
                }
            }

                Item { Layout.fillHeight: true }
            }
        }
    }

    Loader {
        id: compactLoader
        active: pane.compact
        visible: active
        width: pane.width
        sourceComponent: Flow {
            id: chipsFlow
            width: pane.width
            spacing: Theme.dp(4)

        ListModel {
            id: categoryChipModel
            ListElement { key: "friends"; vi: "Bạn bè"; en: "Friends" }
            ListElement { key: "groups"; vi: "Nhóm"; en: "Groups" }
            ListElement { key: "oa"; vi: "OA"; en: "OA" }
            ListElement { key: "strangers"; vi: "Người lạ"; en: "Strangers" }
            ListElement { key: "deleted"; vi: "Đã xóa"; en: "Deleted" }
            ListElement { key: "invites"; vi: "Lời mời"; en: "Requests" }
        }

        Repeater {
            model: categoryChipModel
            Rectangle {
                id: chipItem
                objectName: "contactCategoryChip_" + chipItem.key
                required property string key
                required property string vi
                required property string en
                readonly property bool selected: pane.activeCategory === chipItem.key
                readonly property bool showBadge: chipItem.key === "invites" && ZaloClient.friendRequests.unreadCount > 0
                width: chipRow.implicitWidth + Theme.dp(20)
                height: Math.max(Theme.dp(28), chipRow.implicitHeight + Theme.dp(10))
                radius: height / 2
                color: chipItem.selected ? Theme.zaloBlue : ThemeManager.hoverColor

                Row {
                    id: chipRow
                    anchors.centerIn: parent
                    spacing: Theme.dp(6)

                    ZText {
                        id: chipText
                        anchors.verticalCenter: chipRow.verticalCenter
                        text: chipItem.key === "invites" && !chipItem.showBadge && ZaloClient.contactModel.inviteCount > 0
                              ? I18n.t(chipItem.vi, chipItem.en) + " (" + ZaloClient.contactModel.inviteCount + ")"
                              : I18n.t(chipItem.vi, chipItem.en)
                        font.pixelSize: Theme.fontSmall
                        color: chipItem.selected ? "#FFFFFF" : ThemeManager.textColor
                    }

                    ZBadge {
                        count: ZaloClient.contactModel.inviteCount
                        visible: chipItem.showBadge
                        anchors.verticalCenter: chipRow.verticalCenter
                        sidePadding: 4
                        fontWeight: Font.Bold
                    }
                }

                MouseArea {
                    anchors.fill: parent
                    cursorShape: Qt.PointingHandCursor
                    onClicked: {
                        ZaloClient.contactModel.setCategoryFilter(chipItem.key);
                        if (chipItem.key === "invites") {
                            ZaloClient.friendRequests.markSeen();
                            ZaloClient.friendRequests.refresh();
                        }
                    }
                }
            }
        }
    }
    }
}

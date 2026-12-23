pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ZPopupMenu {
    id: typeFilterMenu
    objectName: "typeFilterMenu"
    required property string filterMode
    required property string currentType
    required property bool triggerHovered
    required property real maxWidth
    required property real maxHeight
    signal markAllReadRequested()

    function scheduleClose(): void {
        filterLeaveTimer.restart();
    }

    ZHoverCloseTimer {
        id: filterLeaveTimer
        triggerHovered: typeFilterMenu.triggerHovered
        menuHovered: filterMenuHover.hovered
        onCloseRequested: typeFilterMenu.close()
    }

    width: Math.max(Theme.dp(200), Math.min(typeFilterMenu.maxWidth, Math.max(labelProbe.item ? (labelProbe.item as Item).implicitWidth : 0, typeProbe.item ? (typeProbe.item as Item).implicitWidth : 0) + leftPadding + rightPadding))
    height: Math.min(filterLoader.implicitHeight + topPadding + bottomPadding, typeFilterMenu.maxHeight)
    contentItem: Flickable {
        id: filterMenuFlick
        implicitWidth: filterLoader.implicitWidth
        clip: true
        contentWidth: width
        contentHeight: filterLoader.implicitHeight
        boundsBehavior: Flickable.StopAtBounds
        HoverHandler {
            id: filterMenuHover
            onHoveredChanged: if (!hovered) filterLeaveTimer.restart()
        }

        Loader {
            id: filterLoader
            width: filterMenuFlick.contentItem.width
            sourceComponent: typeFilterMenu.filterMode === "label" ? labelFilterContent : typeFilterContent
        }
        Loader {
            id: labelProbe
            active: typeFilterMenu.opened
            visible: false
            sourceComponent: labelFilterContent
        }
        Loader {
            id: typeProbe
            active: typeFilterMenu.opened
            visible: false
            sourceComponent: typeFilterContent
        }
    }

    Component {
        id: labelFilterContent
        ColumnLayout {
            spacing: Theme.dp(2)
            ZMenuRow {
                icon: "chat"
                checkable: true
                label: I18n.t("Tất cả hội thoại", "All conversations")
                checked: ZaloClient.conversationModel.labelFilter === 0
                onTriggered: { ZaloClient.conversationModel.setLabelFilter(0); typeFilterMenu.close(); }
            }
            Repeater {
                model: ZaloClient.labelRows.rows
                ZMenuRow {
                    id: labelRow
                    required property LabelView modelData
                    showDot: true
                    checkable: true
                    dotColor: labelRow.modelData.dotColor
                    label: labelRow.modelData.text
                    checked: ZaloClient.conversationModel.labelFilter === labelRow.modelData.id
                    onTriggered: { ZaloClient.conversationModel.setLabelFilter(labelRow.modelData.id); typeFilterMenu.close(); }
                }
            }
            ZMenuDivider {}
            ZMenuRow {
                icon: "edit"
                label: I18n.t("Quản lý thẻ phân loại", "Manage labels")
                onTriggered: { typeFilterMenu.close(); ZaloClient.labels.manageOpen = true; }
            }
        }
    }

    Component {
        id: typeFilterContent
        ColumnLayout {
            spacing: Theme.dp(2)
            ZMenuRow {
                icon: "chat"
                checkable: true
                label: I18n.t("Tất cả hội thoại", "All conversations")
                checked: typeFilterMenu.currentType === "all"
                onTriggered: { ZaloClient.conversationModel.setTypeFilter("all"); typeFilterMenu.close(); }
            }
            ZMenuRow {
                icon: "group"
                checkable: true
                objectName: "typeFilterGroup"
                label: I18n.t("Chỉ hội thoại nhóm", "Groups only")
                checked: typeFilterMenu.currentType === "group"
                onTriggered: { ZaloClient.conversationModel.setTypeFilter("group"); typeFilterMenu.close(); }
            }
            ZMenuRow {
                icon: "user"
                checkable: true
                label: I18n.t("Chỉ hội thoại cá nhân", "Direct chats only")
                checked: typeFilterMenu.currentType === "direct"
                onTriggered: { ZaloClient.conversationModel.setTypeFilter("direct"); typeFilterMenu.close(); }
            }
            ZMenuRow {
                icon: "user_check"
                checkable: true
                objectName: "typeFilterFriend"
                label: I18n.t("Chỉ hội thoại bạn bè", "Friends only")
                checked: typeFilterMenu.currentType === "friend"
                onTriggered: { ZaloClient.conversationModel.setTypeFilter("friend"); typeFilterMenu.close(); }
            }
            ZMenuRow {
                icon: "person_search"
                checkable: true
                objectName: "typeFilterStranger"
                label: I18n.t("Chỉ hội thoại người lạ", "Strangers only")
                checked: typeFilterMenu.currentType === "stranger"
                onTriggered: { ZaloClient.conversationModel.setTypeFilter("stranger"); typeFilterMenu.close(); }
            }
            ZMenuDivider {}
            ZMenuRow {
                objectName: "markAllReadRow"
                enabled: ZaloClient.conversationModel.totalUnreadCount > 0
                icon: "check"
                label: I18n.t("Đánh dấu đã đọc", "Mark as read")
                onTriggered: { typeFilterMenu.close(); typeFilterMenu.markAllReadRequested(); }
            }
        }
    }
}

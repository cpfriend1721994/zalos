pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Item {
    id: menus
    readonly property ConversationMenuState conv: ZaloClient.conversationActions.menuState
    readonly property ConversationBulkState bulk: ZaloClient.conversationActions.bulkState
    property string menuHitMsgId: ""
    property string menuHitConvId: ""
    property string menuHitText: ""

    signal selectRequested(string convId)
    signal bulkFinished()
    signal bulkExitRequested()

    function hitMenuPopup(): ZPopupMenu { return hitMenuLazy.ensure() as ZPopupMenu; }
    function convMenuPopup(): ZPopupMenu { return convMenuLazy.ensure() as ZPopupMenu; }
    function bulkMenuPopup(): ZPopupMenu { return bulkMenuLazy.ensure() as ZPopupMenu; }
    function openConvMenu(id: string, pinned: bool, muted: bool, unread: bool, labelId: int,
                          revealed: bool, px: real, py: real): void {
        ZaloClient.conversationActions.showMenuForRow(id, pinned, muted, unread, labelId, revealed);
        const menu = menus.convMenuPopup();
        menus.popUp(menu, px, py);
    }
    function openConvMenuForId(id: string, revealed: bool, px: real, py: real): void {
        ZaloClient.conversationActions.showMenuFor(id, revealed);
        const menu = menus.convMenuPopup();
        menus.popUp(menu, px, py);
    }
    function openBulkMenu(ids: list<string>, px: real, py: real): void {
        if (!ZaloClient.conversationActions.showBulkMenuFor(ids)) return;
        const menu = menus.bulkMenuPopup();
        menus.popUp(menu, px, py);
    }
    function openBulkMenuAt(ids: list<string>, anchor: Item): void {
        if (!ZaloClient.conversationActions.showBulkMenuFor(ids)) return;
        const menu = menus.bulkMenuPopup();
        PopupPlacement.mapItemToOverlay(anchor, menus, 0, anchor.height + Theme.menuGap);
        menus.popUp(menu, PopupPlacement.mappedX, PopupPlacement.mappedY);
    }
    function finishBulk(): void {
        bulkMenuLazy.close();
        menus.bulkFinished();
    }
    function placeMenu(menu: ZPopupMenu, px: real, py: real): void {
        const h = Math.max(menu.height, menu.implicitHeight);
        menu.x = PopupPlacement.contextLeft(px, menu.width, menus.width);
        menu.y = PopupPlacement.contextTop(py, h, menus.height);
    }
    function popUp(menu: ZPopupMenu, px: real, py: real): void {
        menus.placeMenu(menu, px, py);
        menu.open();
        if (!menu.sheet) menus.placeMenu(menu, px, py);
    }
    function openHitMenu(msgId: string, convId: string, text: string, px: real, py: real): void {
        menus.menuHitMsgId = msgId;
        menus.menuHitConvId = convId;
        menus.menuHitText = text;
        const menu = menus.hitMenuPopup();
        menus.popUp(menu, px, py);
    }

    LazyPopup {
        id: hitMenuLazy
        destroyOnClose: true
        ZPopupMenu {
            id: hitMenu
            contentItem: ColumnLayout {
                id: hitMenuCol
                spacing: Theme.dp(2)
                ZMenuRow {
                    icon: "open_external"
                    label: I18n.t("Mở tin nhắn", "Open message")
                    onTriggered: { hitMenu.close(); ZaloClient.openMessageFromSearch(menus.menuHitConvId, menus.menuHitMsgId); }
                }
                ZMenuRow {
                    visible: menus.menuHitConvId === ZaloClient.currentConversationId
                    icon: "reply"
                    label: I18n.t("Trả lời", "Reply")
                    onTriggered: { hitMenu.close(); ZaloClient.setReplyTarget(menus.menuHitMsgId); }
                }
                ZMenuRow {
                    visible: menus.menuHitConvId === ZaloClient.currentConversationId
                    icon: "forward"
                    label: I18n.t("Chuyển tiếp", "Forward")
                    onTriggered: { hitMenu.close(); ZaloClient.openForwardModal(menus.menuHitMsgId, menus.menuHitText); }
                }
                ZMenuRow {
                    visible: menus.menuHitText !== ""
                    icon: "copy"
                    label: I18n.t("Sao chép", "Copy")
                    onTriggered: { hitMenu.close(); ZaloClient.copyText(menus.menuHitText); }
                }
            }
        }
    }

    ListModel {
        id: muteOptionModel
        ListElement { vi: "1 giờ"; en: "For 1 hour"; seconds: 3600 }
        ListElement { vi: "4 giờ"; en: "For 4 hours"; seconds: 14400 }
        ListElement { vi: "Đến 8 giờ sáng"; en: "Until 8 AM"; seconds: -2 }
        ListElement { vi: "Cho đến khi mở lại"; en: "Until I turn it back on"; seconds: -1 }
    }

    component MuteRow: ZSubMenuRow {
        id: muteRow
        property bool bulk: false
        label: I18n.t("Tắt thông báo", "Mute")
        submenu: ZSubMenu {
            id: muteSubMenu
            objectName: "muteSubMenu"
            minMenuWidth: Theme.dp(120)
            Repeater {
                model: muteSubMenu.opened ? muteOptionModel : null
                ZMenuRow {
                    id: muteChoice
                    required property string vi
                    required property string en
                    required property int seconds
                    label: I18n.t(muteChoice.vi, muteChoice.en)
                    onTriggered: {
                        if (muteRow.bulk) {
                            ZaloClient.conversationActions.muteConversationsFor(menus.bulk.ids, muteChoice.seconds);
                            menus.finishBulk();
                            return;
                        }
                        ZaloClient.conversationActions.muteConversationFor(menus.conv.convId, muteChoice.seconds);
                        muteRow.owner.close();
                    }
                }
            }
        }
    }

    component LabelRow: ZSubMenuRow {
        id: labelRow
        property bool bulk: false
        visible: ZaloClient.labels.loaded
        label: I18n.t("Phân loại", "Label")
        submenu: ZSubMenu {
            id: labelSubMenu
            objectName: "labelSubMenu"
            minMenuWidth: Theme.dp(120)
            Repeater {
                model: (labelSubMenu.opened && ZaloClient.labels.loaded) ? ZaloClient.labelRows.rows : 0
                ZMenuRow {
                    id: labelChoice
                    required property LabelView modelData
                    showDot: true
                    checkable: true
                    dotColor: labelChoice.modelData.dotColor
                    label: labelChoice.modelData.text
                    checked: (labelRow.bulk ? menus.bulk.commonLabelId : menus.conv.labelId) === labelChoice.modelData.id
                    onTriggered: {
                        if (labelRow.bulk) {
                            ZaloClient.conversationActions.labelConversations(menus.bulk.ids, labelChoice.modelData.id);
                            menus.finishBulk();
                            return;
                        }
                        ZaloClient.labels.assign(menus.conv.convId, labelChoice.modelData.id);
                        labelRow.owner.close();
                    }
                }
            }
            ZMenuDivider {}
            ZMenuRow {
                icon: "edit"
                label: I18n.t("Quản lý thẻ phân loại", "Manage labels")
                onTriggered: { labelRow.owner.close(); ZaloClient.labels.manageOpen = true; }
            }
        }
    }

    LazyPopup {
        id: convMenuLazy
        destroyOnClose: true
        ZPopupMenu {
            id: convMenu
            height: Math.min(convMenuCol.implicitHeight + topPadding + bottomPadding, Math.max(Theme.dp(140), menus.height - Theme.dp(24)))

            contentItem: Flickable {
                id: convMenuFlick
                implicitWidth: convMenuCol.implicitWidth
                clip: true
                contentWidth: width
                contentHeight: convMenuCol.implicitHeight
                boundsBehavior: Flickable.StopAtBounds

                ColumnLayout {
                    id: convMenuCol
                    width: convMenuFlick.contentItem.width
                    spacing: Theme.dp(2)
                    ZMenuRow {
                        objectName: "selectManyRow"
                        visible: menus.conv.selectable
                        icon: "grid_view"
                        label: I18n.t("Chọn nhiều hội thoại", "Select conversations")
                        onTriggered: { convMenu.close(); menus.selectRequested(menus.conv.convId); }
                    }
                    ZMenuRow {
                        icon: "pin"
                        label: menus.conv.pinned ? I18n.t("Bỏ ghim hội thoại", "Unpin conversation")
                                                    : I18n.t("Ghim hội thoại", "Pin conversation")
                        onTriggered: { ZaloClient.conversationActions.pinConversation(menus.conv.convId); convMenu.close(); }
                    }
                    ZMenuRow {
                        icon: "check"
                        objectName: "markReadRow"
                        visible: menus.conv.unread && !menus.conv.marked
                        label: I18n.t("Đánh dấu đã đọc", "Mark as read")
                        onTriggered: { ZaloClient.conversationActions.markConversationRead(menus.conv.convId); convMenu.close(); }
                    }
                    ZMenuRow {
                        icon: "mark_unread"
                        readonly property bool marked: menus.conv.marked
                        visible: marked || !menus.conv.unread
                        label: marked ? I18n.t("Bỏ đánh dấu chưa đọc", "Remove unread mark")
                                      : I18n.t("Đánh dấu chưa đọc", "Mark as unread")
                        onTriggered: { ZaloClient.readState.toggleMark(menus.conv.convId); convMenu.close(); }
                    }
                    ZMenuRow {
                        icon: "bell"
                        visible: menus.conv.muted
                        label: I18n.t("Bật thông báo", "Unmute")
                        onTriggered: { ZaloClient.conversationActions.muteConversationFor(menus.conv.convId, 0); convMenu.close(); }
                    }
                    MuteRow {
                        objectName: "muteParentRow"
                        owner: convMenu
                        visible: !menus.conv.muted
                        icon: "bell_off"
                    }
                    LabelRow {
                        owner: convMenu
                        icon: "label"
                    }
                    ZMenuRow {
                        visible: ZaloClient.serverSettings.splitPriorityInbox
                        icon: "archive"
                        readonly property bool archived: ZaloClient.conversationActions.isConversationArchived(menus.conv.convId)
                        label: archived ? I18n.t("Đưa về hội thoại chính", "Move back to main chats")
                                        : I18n.t("Chuyển sang mục Khác", "Move to Other chats")
                        onTriggered: { ZaloClient.conversationActions.archiveConversation(menus.conv.convId, !archived); convMenu.close(); }
                    }
                    ZMenuRow {
                        icon: hidden ? "eye" : "eye_off"
                        readonly property bool hidden: ZaloClient.isConversationHidden(menus.conv.convId)
                        visible: hidden || ZaloClient.canHideConversation(menus.conv.convId)
                        label: hidden ? I18n.t("Bỏ ẩn trò chuyện", "Unhide conversation")
                                      : I18n.t("Ẩn trò chuyện", "Hide conversation")
                        onTriggered: {
                            const id = menus.conv.convId;
                            const bypass = menus.conv.revealed || id === ZaloClient.currentConversationId;
                            convMenu.close();
                            ZaloClient.requestHiddenFlow(hidden ? "unhide" : "hide", id, bypass);
                        }
                    }
                    ZMenuRow {
                        icon: "trash"
                        danger: true
                        label: I18n.t("Xóa hội thoại", "Delete conversation")
                        onTriggered: { convMenu.close(); deleteConfirmLazy.open(); }
                    }
                }
            }
        }
    }

    LazyPopup {
        id: deleteConfirmLazy
        destroyOnClose: true
        ZConfirmDialog {
            maxWidth: 340
            danger: true
            title: I18n.t("Xóa hội thoại", "Delete conversation")
            message: I18n.t("Toàn bộ tin nhắn của hội thoại này sẽ bị xóa ở phía bạn trên mọi thiết bị. Người kia vẫn giữ tin nhắn.",
                            "All messages of this conversation will be deleted for you on every device. The other side keeps them.")
            okText: I18n.t("Xóa", "Delete")
            onAccepted: ZaloClient.removal.deleteConversationWithUndo(menus.conv.convId)
        }
    }

    LazyPopup {
        id: bulkMenuLazy
        destroyOnClose: true
        ZPopupMenu {
            id: bulkMenu
            objectName: "bulkConversationMenu"
            height: Math.min(bulkMenuCol.implicitHeight + topPadding + bottomPadding, Math.max(Theme.dp(140), menus.height - Theme.dp(24)))

            contentItem: Flickable {
                id: bulkMenuFlick
                implicitWidth: bulkMenuCol.implicitWidth
                clip: true
                contentWidth: width
                contentHeight: bulkMenuCol.implicitHeight
                boundsBehavior: Flickable.StopAtBounds

                ColumnLayout {
                    id: bulkMenuCol
                    width: bulkMenuFlick.contentItem.width
                    spacing: Theme.dp(2)
                    ZMenuHeader {
                        text: I18n.t("Đã chọn %1 hội thoại", "%1 conversations selected").arg(menus.bulk.count)
                        color: ThemeManager.secondaryTextColor
                        font.pixelSize: Theme.fontSmall
                    }
                    ZMenuRow {
                        objectName: "bulkPinRow"
                        label: menus.bulk.allPinned ? I18n.t("Bỏ ghim hội thoại", "Unpin conversations")
                                                   : I18n.t("Ghim hội thoại", "Pin conversations")
                        onTriggered: { ZaloClient.conversationActions.pinConversations(menus.bulk.ids, !menus.bulk.allPinned); menus.finishBulk(); }
                    }
                    ZMenuRow {
                        objectName: "bulkReadRow"
                        label: menus.bulk.anyUnread ? I18n.t("Đánh dấu đã đọc", "Mark as read")
                                                   : I18n.t("Đánh dấu chưa đọc", "Mark as unread")
                        onTriggered: {
                            if (menus.bulk.anyUnread) ZaloClient.conversationActions.markConversationsRead(menus.bulk.ids);
                            else ZaloClient.conversationActions.markConversationsUnread(menus.bulk.ids);
                            menus.finishBulk();
                        }
                    }
                    ZMenuRow {
                        objectName: "bulkUnmuteRow"
                        visible: menus.bulk.allMuted
                        label: I18n.t("Bật thông báo", "Unmute")
                        onTriggered: { ZaloClient.conversationActions.muteConversationsFor(menus.bulk.ids, 0); menus.finishBulk(); }
                    }
                    MuteRow {
                        objectName: "bulkMuteParentRow"
                        owner: bulkMenu
                        bulk: true
                        visible: !menus.bulk.allMuted
                    }
                    ZMenuDivider {
                        visible: ZaloClient.labels.loaded
                    }
                    LabelRow {
                        owner: bulkMenu
                        bulk: true
                    }
                    ZMenuDivider { visible: ZaloClient.serverSettings.splitPriorityInbox }
                    ZMenuRow {
                        objectName: "bulkArchiveRow"
                        visible: ZaloClient.serverSettings.splitPriorityInbox
                        label: menus.bulk.allArchived ? I18n.t("Đưa về hội thoại chính", "Move back to main chats")
                                                     : I18n.t("Chuyển sang mục Khác", "Move to Other chats")
                        onTriggered: { ZaloClient.conversationActions.archiveConversations(menus.bulk.ids, !menus.bulk.allArchived); menus.finishBulk(); }
                    }
                    ZMenuRow {
                        objectName: "bulkDeleteRow"
                        danger: true
                        label: I18n.t("Xóa hội thoại", "Delete conversations")
                        onTriggered: { bulkMenu.close(); bulkDeleteConfirmLazy.open(); }
                    }
                    ZMenuDivider {}
                    ZMenuRow {
                        objectName: "bulkExitRow"
                        label: I18n.t("Bỏ chọn tất cả", "Clear selection")
                        onTriggered: { bulkMenu.close(); menus.bulkExitRequested(); }
                    }
                }
            }
        }
    }

    LazyPopup {
        id: bulkDeleteConfirmLazy
        destroyOnClose: true
        ZConfirmDialog {
            id: bulkDeleteConfirm
            objectName: "bulkDeleteConfirm"
            maxWidth: 360
            danger: true
            title: I18n.t("Xóa %1 hội thoại", "Delete %1 conversations").arg(menus.bulk.count)
            message: I18n.t("Toàn bộ tin nhắn của các hội thoại đã chọn sẽ bị xóa ở phía bạn trên mọi thiết bị. Người kia vẫn giữ tin nhắn.",
                            "All messages of the selected conversations will be deleted for you on every device. The other side keeps them.")
            okText: I18n.t("Xóa", "Delete")
            onAccepted: { ZaloClient.conversationActions.deleteConversationsWithUndo(menus.bulk.ids); menus.bulkFinished(); }
        }
    }
}

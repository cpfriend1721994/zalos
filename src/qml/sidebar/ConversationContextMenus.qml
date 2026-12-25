pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Templates as T
import QtQuick.Layouts
import Zalos

Item {
    id: menus
    property string menuConvId: ""
    property bool menuConvPinned: false
    property bool menuConvMuted: false
    property bool menuConvUnread: false
    property bool menuConvMarked: false
    property int menuConvLabelId: 0
    property bool menuConvRevealed: false
    property int menuRevision: 0
    property string menuHitMsgId: ""
    property string menuHitConvId: ""
    property string menuHitText: ""
    property bool menuConvSelectable: false
    property list<string> bulkIds: []
    property int bulkCount: 0
    property bool bulkAllPinned: false
    property bool bulkAnyUnread: false
    property bool bulkAllMuted: false
    property bool bulkAllArchived: false
    property int bulkLabelId: 0
    property bool labelForBulk: false
    property bool muteForBulk: false
    property ZPopupMenu hitMenuItem: null
    property ZPopupMenu convMenuItem: null
    property ZPopupMenu bulkMenuItem: null
    property ZPopupMenu muteSubMenuItem: null
    property ZPopupMenu labelSubMenuItem: null
    property ZConfirmDialog deleteConfirmItem: null
    property ZConfirmDialog bulkDeleteConfirmItem: null
    property Item muteAnchorRow: null
    property Item labelAnchorRow: null
    property bool convMuteRowHovered: false
    property bool bulkMuteRowHovered: false
    property bool muteSubHovered: false
    property bool convLabelRowHovered: false
    property bool bulkLabelRowHovered: false
    property bool labelSubHovered: false

    signal selectRequested(string convId)
    signal bulkFinished()
    signal bulkExitRequested()

    function hitMenuPopup(): ZPopupMenu {
        if (!menus.hitMenuItem) menus.hitMenuItem = hitMenuComponent.createObject(menus, { parent: menus }) as ZPopupMenu;
        return menus.hitMenuItem;
    }
    function convMenuPopup(): ZPopupMenu {
        if (!menus.convMenuItem) menus.convMenuItem = convMenuComponent.createObject(menus, { parent: menus }) as ZPopupMenu;
        return menus.convMenuItem;
    }
    function bulkMenuPopup(): ZPopupMenu {
        if (!menus.bulkMenuItem) menus.bulkMenuItem = bulkMenuComponent.createObject(menus, { parent: menus }) as ZPopupMenu;
        return menus.bulkMenuItem;
    }
    function muteSubMenuPopup(): ZPopupMenu {
        if (!menus.muteSubMenuItem) menus.muteSubMenuItem = muteSubMenuComponent.createObject(menus) as ZPopupMenu;
        return menus.muteSubMenuItem;
    }
    function labelSubMenuPopup(): ZPopupMenu {
        if (!menus.labelSubMenuItem) menus.labelSubMenuItem = labelSubMenuComponent.createObject(menus) as ZPopupMenu;
        return menus.labelSubMenuItem;
    }
    function deleteDialog(): ZConfirmDialog {
        if (!menus.deleteConfirmItem) menus.deleteConfirmItem = deleteConfirmComponent.createObject(menus) as ZConfirmDialog;
        return menus.deleteConfirmItem;
    }
    function bulkDeleteDialog(): ZConfirmDialog {
        if (!menus.bulkDeleteConfirmItem) menus.bulkDeleteConfirmItem = bulkDeleteConfirmComponent.createObject(menus) as ZConfirmDialog;
        return menus.bulkDeleteConfirmItem;
    }
    function closeMuteSubMenu(): void {
        if (menus.muteSubMenuItem) menus.muteSubMenuItem.close();
    }
    function closeLabelSubMenu(): void {
        if (menus.labelSubMenuItem) menus.labelSubMenuItem.close();
    }

    function openConvMenu(id: string, pinned: bool, muted: bool, unread: bool, labelId: int,
                          revealed: bool, px: real, py: real): void {
        menus.menuConvId = id;
        menus.menuConvPinned = pinned;
        menus.menuConvMuted = muted;
        menus.menuConvUnread = unread;
        menus.menuConvMarked = ZaloClient.readState.isMarkedUnread(id);
        menus.menuConvLabelId = labelId;
        menus.menuConvRevealed = revealed;
        menus.menuConvSelectable = true;
        menus.menuRevision++;
        menus.showConvMenu(px, py);
    }
    function openConvMenuForId(id: string, revealed: bool, px: real, py: real): void {
        const state = ZaloClient.menuStateOf(id) as ConversationMenuState;
        menus.menuConvId = id;
        menus.menuConvPinned = state.pinned;
        menus.menuConvMuted = state.muted;
        menus.menuConvUnread = state.unread;
        menus.menuConvMarked = ZaloClient.readState.isMarkedUnread(id);
        menus.menuConvLabelId = state.labelId;
        menus.menuConvRevealed = revealed;
        menus.menuConvSelectable = false;
        menus.menuRevision++;
        menus.showConvMenu(px, py);
    }
    function openBulkMenu(ids: list<string>, px: real, py: real): void {
        menus.showBulkMenu(ZaloClient.bulkStateOf(ids) as ConversationBulkState, px, py);
    }
    function openBulkMenuAt(ids: list<string>, anchor: Item): void {
        const state = ZaloClient.bulkStateOf(ids) as ConversationBulkState;
        PopupPlacement.mapItemToOverlay(anchor, menus, 0, anchor.height + Theme.menuGap);
        menus.showBulkMenu(state, PopupPlacement.mappedX, PopupPlacement.mappedY);
    }
    function showBulkMenu(state: ConversationBulkState, px: real, py: real): void {
        if (state.count === 0) {
            ZaloClient.showNotice(I18n.t("Hãy chọn ít nhất một hội thoại", "Select at least one conversation"));
            return;
        }
        menus.bulkIds = state.ids;
        menus.bulkCount = state.count;
        menus.bulkAllPinned = state.allPinned;
        menus.bulkAnyUnread = state.anyUnread;
        menus.bulkAllMuted = state.allMuted;
        menus.bulkAllArchived = state.allArchived;
        menus.bulkLabelId = state.commonLabelId;
        const menu = menus.bulkMenuPopup();
        menus.placeMenu(menu, px, py);
        menu.open();
        if (!menu.sheet) menus.placeMenu(menu, px, py);
    }
    function finishBulk(): void {
        menus.closeLabelSubMenu();
        menus.closeMuteSubMenu();
        if (menus.bulkMenuItem) menus.bulkMenuItem.close();
        menus.bulkFinished();
    }
    function placeMenu(menu: ZPopupMenu, px: real, py: real): void {
        const h = Math.max(menu.height, menu.implicitHeight);
        menu.x = PopupPlacement.contextLeft(px, menu.width, menus.width);
        menu.y = PopupPlacement.contextTop(py, h, menus.height);
    }
    function showConvMenu(px: real, py: real): void {
        const menu = menus.convMenuPopup();
        menus.placeMenu(menu, px, py);
        menu.open();
        if (!menu.sheet) menus.placeMenu(menu, px, py);
    }
    function openHitMenu(msgId: string, convId: string, text: string, px: real, py: real): void {
        menus.menuHitMsgId = msgId;
        menus.menuHitConvId = convId;
        menus.menuHitText = text;
        const menu = menus.hitMenuPopup();
        menus.placeMenu(menu, px, py);
        menu.open();
        if (!menu.sheet) menus.placeMenu(menu, px, py);
    }

    Component {
        id: hitMenuComponent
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

    function positionLabelSubMenu(): void {
        const overlay = T.Overlay.overlay;
        if (overlay === null) return;
        const owner = menus.labelForBulk ? menus.bulkMenuItem : menus.convMenuItem;
        if (!menus.labelSubMenuItem || !owner || !menus.labelAnchorRow) return;
        const overlap = -Theme.dp(4);
        PopupPlacement.placeSubMenuAt(menus.labelSubMenuItem, owner.background, menus.labelAnchorRow, overlay, overlap);
    }

    function positionMuteSubMenu(): void {
        const overlay = T.Overlay.overlay;
        if (overlay === null) return;
        const owner = menus.muteForBulk ? menus.bulkMenuItem : menus.convMenuItem;
        if (!menus.muteSubMenuItem || !owner || !menus.muteAnchorRow) return;
        const overlap = -Theme.dp(4);
        PopupPlacement.placeSubMenuAt(menus.muteSubMenuItem, owner.background, menus.muteAnchorRow, overlay, overlap);
    }

    function openMuteSubMenu(forBulk: bool, row: Item): void {
        menus.muteForBulk = forBulk;
        menus.muteAnchorRow = row;
        menus.closeLabelSubMenu();
        const subMenu = menus.muteSubMenuPopup();
        const subOpened = subMenu.opened;
        menus.positionMuteSubMenu();
        if (!subOpened) {
            subMenu.open();
            menus.positionMuteSubMenu();
        }
    }

    function openLabelSubMenu(row: Item): void {
        menus.labelForBulk = false;
        menus.showLabelSubMenu(row);
    }

    function openBulkLabelSubMenu(row: Item): void {
        menus.labelForBulk = true;
        menus.showLabelSubMenu(row);
    }

    function showLabelSubMenu(row: Item): void {
        menus.labelAnchorRow = row;
        menus.closeMuteSubMenu();
        const subMenu = menus.labelSubMenuPopup();
        const subOpened = subMenu.opened;
        menus.positionLabelSubMenu();
        if (!subOpened) {
            subMenu.open();
            menus.positionLabelSubMenu();
        }
    }

    ZHoverCloseTimer {
        id: muteSubLeaveTimer
        triggerHovered: menus.muteForBulk ? menus.bulkMuteRowHovered : menus.convMuteRowHovered
        menuHovered: menus.muteSubHovered
        onCloseRequested: menus.closeMuteSubMenu()
    }

    ZHoverCloseTimer {
        id: labelSubLeaveTimer
        triggerHovered: menus.labelForBulk ? menus.bulkLabelRowHovered : menus.convLabelRowHovered
        menuHovered: menus.labelSubHovered
        onCloseRequested: menus.closeLabelSubMenu()
    }

    ListModel {
        id: muteOptionModel
        ListElement { vi: "1 giờ"; en: "For 1 hour"; seconds: 3600 }
        ListElement { vi: "4 giờ"; en: "For 4 hours"; seconds: 14400 }
        ListElement { vi: "Đến 8 giờ sáng"; en: "Until 8 AM"; seconds: -2 }
        ListElement { vi: "Cho đến khi mở lại"; en: "Until I turn it back on"; seconds: -1 }
    }

    Component {
        id: muteSubMenuComponent
        ZPopupMenu {
            id: muteSubMenu
            objectName: "muteSubMenu"
            minMenuWidth: Theme.dp(120)
            parent: T.Overlay.overlay
            onWidthChanged: if (muteSubMenu.opened) menus.positionMuteSubMenu()
            onHeightChanged: if (muteSubMenu.opened) menus.positionMuteSubMenu()

            contentItem: ColumnLayout {
                spacing: Theme.dp(2)
                HoverHandler {
                    id: muteSubHover
                    onHoveredChanged: {
                        menus.muteSubHovered = muteSubHover.hovered;
                        if (!muteSubHover.hovered) muteSubLeaveTimer.restart();
                    }
                }
                Repeater {
                    model: muteSubMenu.opened ? muteOptionModel : null
                    ZMenuRow {
                        id: muteChoice
                        required property string vi
                        required property string en
                        required property int seconds
                        label: I18n.t(muteChoice.vi, muteChoice.en)
                        onTriggered: {
                            if (menus.muteForBulk) {
                                ZaloClient.muteConversationsFor(menus.bulkIds, muteChoice.seconds);
                                menus.finishBulk();
                                return;
                            }
                            ZaloClient.muteConversationFor(menus.menuConvId, muteChoice.seconds);
                            muteSubMenu.close();
                            if (menus.convMenuItem) menus.convMenuItem.close();
                        }
                    }
                }
            }
        }
    }

    Component {
        id: labelSubMenuComponent
        ZPopupMenu {
            id: labelSubMenu
            objectName: "labelSubMenu"
            minMenuWidth: Theme.dp(120)
            parent: T.Overlay.overlay
            onWidthChanged: if (labelSubMenu.opened) menus.positionLabelSubMenu()
            onHeightChanged: if (labelSubMenu.opened) menus.positionLabelSubMenu()

            contentItem: ColumnLayout {
                spacing: Theme.dp(2)
                HoverHandler {
                    id: labelSubHover
                    onHoveredChanged: {
                        menus.labelSubHovered = labelSubHover.hovered;
                        if (!labelSubHover.hovered) labelSubLeaveTimer.restart();
                    }
                }
                Repeater {
                    model: (labelSubMenu.opened && ZaloClient.labels.loaded) ? ZaloClient.labelRows.rows : 0
                    ZMenuRow {
                        id: labelChoice
                        required property LabelView modelData
                        showDot: true
                        checkable: true
                        dotColor: labelChoice.modelData.dotColor
                        label: labelChoice.modelData.text
                        checked: menus.labelForBulk ? menus.bulkLabelId === labelChoice.modelData.id
                                                    : menus.menuConvLabelId === labelChoice.modelData.id
                        onTriggered: {
                            if (menus.labelForBulk) {
                                ZaloClient.labelConversations(menus.bulkIds, labelChoice.modelData.id);
                                menus.finishBulk();
                                return;
                            }
                            ZaloClient.labels.assign(menus.menuConvId, labelChoice.modelData.id);
                            labelSubMenu.close();
                            if (menus.convMenuItem) menus.convMenuItem.close();
                        }
                    }
                }
                ZMenuDivider {}
                ZMenuRow {
                    icon: "edit"
                    label: I18n.t("Quản lý thẻ phân loại", "Manage labels")
                    onTriggered: {
                        labelSubMenu.close();
                        if (menus.convMenuItem) menus.convMenuItem.close();
                        if (menus.bulkMenuItem) menus.bulkMenuItem.close();
                        ZaloClient.labels.manageOpen = true;
                    }
                }
            }
        }
    }

    Component {
        id: convMenuComponent
        ZPopupMenu {
            id: convMenu
            onClosed: { menus.closeLabelSubMenu(); menus.closeMuteSubMenu(); }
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
                        visible: menus.menuConvSelectable
                        icon: "grid_view"
                        label: I18n.t("Chọn nhiều hội thoại", "Select conversations")
                        onTriggered: { convMenu.close(); menus.selectRequested(menus.menuConvId); }
                    }
                    ZMenuRow {
                        icon: "pin"
                        label: menus.menuConvPinned ? I18n.t("Bỏ ghim hội thoại", "Unpin conversation")
                                                    : I18n.t("Ghim hội thoại", "Pin conversation")
                        onTriggered: { ZaloClient.pinConversation(menus.menuConvId); convMenu.close(); }
                    }
                    ZMenuRow {
                        icon: "check"
                        objectName: "markReadRow"
                        visible: menus.menuConvUnread === true && menus.menuConvMarked !== true
                        label: I18n.t("Đánh dấu đã đọc", "Mark as read")
                        onTriggered: { ZaloClient.markConversationRead(menus.menuConvId); convMenu.close(); }
                    }
                    ZMenuRow {
                        icon: "mark_unread"
                        readonly property bool marked: menus.menuConvMarked === true
                        visible: marked || !menus.menuConvUnread
                        label: marked ? I18n.t("Bỏ đánh dấu chưa đọc", "Remove unread mark")
                                      : I18n.t("Đánh dấu chưa đọc", "Mark as unread")
                        onTriggered: { ZaloClient.readState.toggleMark(menus.menuConvId); convMenu.close(); }
                    }
                    ZMenuRow {
                        icon: "bell"
                        visible: menus.menuConvMuted === true
                        label: I18n.t("Bật thông báo", "Unmute")
                        onTriggered: { ZaloClient.muteConversationFor(menus.menuConvId, 0); convMenu.close(); }
                    }
                    ZMenuRow {
                        icon: "bell_off"
                        id: muteParentRow
                        objectName: "muteParentRow"
                        visible: menus.menuConvMuted !== true
                        label: I18n.t("Tắt thông báo", "Mute")
                        hasSubmenu: true
                        onTriggered: menus.openMuteSubMenu(false, muteParentRow)
                        HoverHandler {
                            id: muteParentHover
                            onHoveredChanged: {
                                menus.convMuteRowHovered = muteParentHover.hovered;
                                if (muteParentHover.hovered) menus.openMuteSubMenu(false, muteParentRow);
                                else muteSubLeaveTimer.restart();
                            }
                        }
                    }
                    ZMenuRow {
                        icon: "label"
                        id: labelParentRow
                        visible: ZaloClient.labels.loaded
                        label: I18n.t("Phân loại", "Label")
                        hasSubmenu: true
                        onTriggered: menus.openLabelSubMenu(labelParentRow)
                        HoverHandler {
                            id: labelParentHover
                            onHoveredChanged: {
                                menus.convLabelRowHovered = labelParentHover.hovered;
                                if (labelParentHover.hovered) menus.openLabelSubMenu(labelParentRow);
                                else labelSubLeaveTimer.restart();
                            }
                        }
                    }
                    ZMenuRow {
                        visible: ZaloClient.splitPriorityInbox
                        icon: "archive"
                        readonly property bool archived: (menus.menuRevision >= 0 && ZaloClient.isConversationArchived(menus.menuConvId))
                        label: archived ? I18n.t("Đưa về hội thoại chính", "Move back to main chats")
                                        : I18n.t("Chuyển sang mục Khác", "Move to Other chats")
                        onTriggered: { ZaloClient.archiveConversation(menus.menuConvId, !archived); convMenu.close(); }
                    }
                    ZMenuRow {
                        icon: hidden ? "eye" : "eye_off"
                        readonly property bool hidden: (menus.menuRevision >= 0 && ZaloClient.isConversationHidden(menus.menuConvId))
                        visible: hidden || (menus.menuRevision >= 0 && ZaloClient.canHideConversation(menus.menuConvId))
                        label: hidden ? I18n.t("Bỏ ẩn trò chuyện", "Unhide conversation")
                                      : I18n.t("Ẩn trò chuyện", "Hide conversation")
                        onTriggered: {
                            const id = menus.menuConvId;
                            const bypass = !!menus.menuConvRevealed || id === ZaloClient.currentConversationId;
                            convMenu.close();
                            ZaloClient.requestHiddenFlow(hidden ? "unhide" : "hide", id, bypass);
                        }
                    }
                    ZMenuRow {
                        icon: "trash"
                        danger: true
                        label: I18n.t("Xóa hội thoại", "Delete conversation")
                        onTriggered: { convMenu.close(); menus.deleteDialog().open(); }
                    }
                }
            }
        }
    }

    Component {
        id: deleteConfirmComponent
        ZConfirmDialog {
            id: deleteConfirm
            maxWidth: 340
            danger: true
            title: I18n.t("Xóa hội thoại", "Delete conversation")
            message: I18n.t("Toàn bộ tin nhắn của hội thoại này sẽ bị xóa ở phía bạn trên mọi thiết bị. Người kia vẫn giữ tin nhắn.",
                            "All messages of this conversation will be deleted for you on every device. The other side keeps them.")
            okText: I18n.t("Xóa", "Delete")
            onAccepted: ZaloClient.removal.deleteConversationWithUndo(menus.menuConvId)
        }
    }

    Component {
        id: bulkMenuComponent
        ZPopupMenu {
            id: bulkMenu
            objectName: "bulkConversationMenu"
            onClosed: {
                if (menus.labelForBulk) menus.closeLabelSubMenu();
                if (menus.muteForBulk) menus.closeMuteSubMenu();
            }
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
                        text: I18n.t("Đã chọn %1 hội thoại", "%1 conversations selected").arg(menus.bulkCount)
                        color: ThemeManager.secondaryTextColor
                        font.pixelSize: Theme.fontSmall
                    }
                    ZMenuRow {
                        objectName: "bulkPinRow"
                        label: menus.bulkAllPinned ? I18n.t("Bỏ ghim hội thoại", "Unpin conversations")
                                                   : I18n.t("Ghim hội thoại", "Pin conversations")
                        onTriggered: { ZaloClient.pinConversations(menus.bulkIds, !menus.bulkAllPinned); menus.finishBulk(); }
                    }
                    ZMenuRow {
                        objectName: "bulkReadRow"
                        label: menus.bulkAnyUnread ? I18n.t("Đánh dấu đã đọc", "Mark as read")
                                                   : I18n.t("Đánh dấu chưa đọc", "Mark as unread")
                        onTriggered: {
                            if (menus.bulkAnyUnread) ZaloClient.markConversationsRead(menus.bulkIds);
                            else ZaloClient.markConversationsUnread(menus.bulkIds);
                            menus.finishBulk();
                        }
                    }
                    ZMenuRow {
                        objectName: "bulkUnmuteRow"
                        visible: menus.bulkAllMuted
                        label: I18n.t("Bật thông báo", "Unmute")
                        onTriggered: { ZaloClient.muteConversationsFor(menus.bulkIds, 0); menus.finishBulk(); }
                    }
                    ZMenuRow {
                        id: bulkMuteParentRow
                        objectName: "bulkMuteParentRow"
                        visible: !menus.bulkAllMuted
                        label: I18n.t("Tắt thông báo", "Mute")
                        hasSubmenu: true
                        onTriggered: menus.openMuteSubMenu(true, bulkMuteParentRow)
                        HoverHandler {
                            id: bulkMuteParentHover
                            onHoveredChanged: {
                                menus.bulkMuteRowHovered = bulkMuteParentHover.hovered;
                                if (bulkMuteParentHover.hovered) menus.openMuteSubMenu(true, bulkMuteParentRow);
                                else muteSubLeaveTimer.restart();
                            }
                        }
                    }
                    ZMenuDivider {
                        visible: ZaloClient.labels.loaded
                    }
                    ZMenuRow {
                        id: bulkLabelParentRow
                        visible: ZaloClient.labels.loaded
                        label: I18n.t("Phân loại", "Label")
                        hasSubmenu: true
                        onTriggered: menus.openBulkLabelSubMenu(bulkLabelParentRow)
                        HoverHandler {
                            id: bulkLabelParentHover
                            onHoveredChanged: {
                                menus.bulkLabelRowHovered = bulkLabelParentHover.hovered;
                                if (bulkLabelParentHover.hovered) menus.openBulkLabelSubMenu(bulkLabelParentRow);
                                else labelSubLeaveTimer.restart();
                            }
                        }
                    }
                    ZMenuDivider { visible: ZaloClient.splitPriorityInbox }
                    ZMenuRow {
                        objectName: "bulkArchiveRow"
                        visible: ZaloClient.splitPriorityInbox
                        label: menus.bulkAllArchived ? I18n.t("Đưa về hội thoại chính", "Move back to main chats")
                                                     : I18n.t("Chuyển sang mục Khác", "Move to Other chats")
                        onTriggered: { ZaloClient.archiveConversations(menus.bulkIds, !menus.bulkAllArchived); menus.finishBulk(); }
                    }
                    ZMenuRow {
                        objectName: "bulkDeleteRow"
                        danger: true
                        label: I18n.t("Xóa hội thoại", "Delete conversations")
                        onTriggered: { bulkMenu.close(); menus.bulkDeleteDialog().open(); }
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

    Component {
        id: bulkDeleteConfirmComponent
        ZConfirmDialog {
            id: bulkDeleteConfirm
            objectName: "bulkDeleteConfirm"
            maxWidth: 360
            danger: true
            title: I18n.t("Xóa %1 hội thoại", "Delete %1 conversations").arg(menus.bulkCount)
            message: I18n.t("Toàn bộ tin nhắn của các hội thoại đã chọn sẽ bị xóa ở phía bạn trên mọi thiết bị. Người kia vẫn giữ tin nhắn.",
                            "All messages of the selected conversations will be deleted for you on every device. The other side keeps them.")
            okText: I18n.t("Xóa", "Delete")
            onAccepted: { ZaloClient.deleteConversationsWithUndo(menus.bulkIds); menus.bulkFinished(); }
        }
    }
}

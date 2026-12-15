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

    function openConvMenu(id: string, pinned: bool, muted: bool, unread: bool, labelId: int,
                          revealed: bool, px: real, py: real): void {
        menus.menuConvId = id;
        menus.menuConvPinned = pinned;
        menus.menuConvMuted = muted;
        menus.menuConvUnread = unread;
        menus.menuConvMarked = ZaloClient.isMarkedUnread(id);
        menus.menuConvLabelId = labelId;
        menus.menuConvRevealed = revealed;
        menus.menuRevision++;
        menus.placeConvMenu(px, py);
        convMenu.open();
    }
    function placeConvMenu(px: real, py: real): void {
        const h = Math.max(convMenu.height, convMenu.implicitHeight);
        convMenu.x = PopupPlacement.contextLeft(px, convMenu.width, menus.width);
        convMenu.y = PopupPlacement.contextTop(py, h, menus.height);
    }
    function openHitMenu(msgId: string, convId: string, text: string, px: real, py: real): void {
        menus.menuHitMsgId = msgId;
        menus.menuHitConvId = convId;
        menus.menuHitText = text;
        menus.placeHitMenu(px, py);
        hitMenu.open();
    }
    function placeHitMenu(px: real, py: real): void {
        const h = Math.max(hitMenu.height, hitMenu.implicitHeight);
        hitMenu.x = PopupPlacement.contextLeft(px, hitMenu.width, menus.width);
        hitMenu.y = PopupPlacement.contextTop(py, h, menus.height);
    }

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

    function positionLabelSubMenu(): void {
        const overlay = T.Overlay.overlay;
        if (overlay === null) return;
        const gap = Theme.dp(4);
        const dp6 = Theme.dp(6);
        const overlayW = overlay.width;
        const overlayH = overlay.height;
        const parentW = convMenu.width;
        const subW = Math.max(labelSubMenu.width, labelSubMenu.implicitWidth);
        const subH = Math.max(labelSubMenu.height, labelSubMenu.implicitHeight);
        const convOriginX = PopupPlacement.mapX(menus, overlay, convMenu.x, convMenu.y);
        const convOriginY = PopupPlacement.mapY(menus, overlay, convMenu.x, convMenu.y);
        const rowOriginY = PopupPlacement.mapY(labelParentRow, overlay, 0, 0);
        const rightX = convOriginX + parentW + gap;
        const leftX = convOriginX - subW - gap;
        if (rightX + subW <= overlayW - 8) {
            labelSubMenu.x = rightX;
        } else if (leftX >= 8) {
            labelSubMenu.x = leftX;
        } else if (parentW + gap + subW <= overlayW - 16) {
            const shiftedOverlayX = Math.max(8, overlayW - 8 - subW - gap - parentW);
            convMenu.x = PopupPlacement.mapX(overlay, menus, shiftedOverlayX, convOriginY);
            labelSubMenu.x = shiftedOverlayX + parentW + gap;
        } else {
            labelSubMenu.x = Math.max(8, Math.min(rightX, overlayW - subW - 8));
        }
        labelSubMenu.y = Math.max(8, Math.min(rowOriginY - dp6, overlayH - subH - 8));
    }

    function openLabelSubMenu(): void {
        const subOpened = labelSubMenu.opened;
        menus.positionLabelSubMenu();
        if (!subOpened) {
            labelSubMenu.open();
            menus.positionLabelSubMenu();
        }
    }

    ZPopupMenu {
        id: labelSubMenu
        objectName: "labelSubMenu"
        parent: T.Overlay.overlay
        onWidthChanged: if (labelSubMenu.opened) menus.positionLabelSubMenu()
        onHeightChanged: if (labelSubMenu.opened) menus.positionLabelSubMenu()

        Timer {
            id: labelSubLeaveTimer
            interval: 220
            onTriggered: if (!labelParentHover.hovered && !labelSubHover.hovered) labelSubMenu.close()
        }
        function scheduleClose(): void {
            labelSubLeaveTimer.restart();
        }

        contentItem: ColumnLayout {
            spacing: Theme.dp(2)
            HoverHandler {
                id: labelSubHover
                onHoveredChanged: if (!hovered) labelSubLeaveTimer.restart()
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
                    checked: menus.menuConvLabelId === labelChoice.modelData.id
                    onTriggered: { ZaloClient.labels.assign(menus.menuConvId, labelChoice.modelData.id); labelSubMenu.close(); convMenu.close(); }
                }
            }
            ZMenuDivider {}
            ZMenuRow {
                icon: "edit"
                label: I18n.t("Quản lý thẻ phân loại", "Manage labels")
                onTriggered: { labelSubMenu.close(); convMenu.close(); ZaloClient.labels.manageOpen = true; }
            }
        }
    }

    ZPopupMenu {
        id: convMenu
        onClosed: labelSubMenu.close()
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
                    icon: "pin"
                    label: menus.menuConvPinned ? I18n.t("Bỏ ghim hội thoại", "Unpin conversation")
                                                : I18n.t("Ghim hội thoại", "Pin conversation")
                    onTriggered: { ZaloClient.pinConversation(menus.menuConvId); convMenu.close(); }
                }
                ZMenuRow {
                    objectName: "markReadRow"
                    visible: menus.menuConvUnread === true && menus.menuConvMarked !== true
                    icon: "check"
                    label: I18n.t("Đánh dấu đã đọc", "Mark as read")
                    onTriggered: { ZaloClient.markConversationRead(menus.menuConvId); convMenu.close(); }
                }
                ZMenuRow {
                    readonly property bool marked: menus.menuConvMarked === true
                    visible: marked || !menus.menuConvUnread
                    icon: "mark_unread"
                    label: marked ? I18n.t("Bỏ đánh dấu chưa đọc", "Remove unread mark")
                                  : I18n.t("Đánh dấu chưa đọc", "Mark as unread")
                    onTriggered: { ZaloClient.toggleUnreadMark(menus.menuConvId); convMenu.close(); }
                }
                ZMenuRow {
                    visible: menus.menuConvMuted === true
                    icon: "bell"
                    label: I18n.t("Bật thông báo", "Unmute")
                    onTriggered: { ZaloClient.muteConversationFor(menus.menuConvId, 0); convMenu.close(); }
                }
                ListModel {
                    id: muteOptionModel
                    ListElement { vi: "Tắt thông báo 1 giờ"; en: "Mute for 1 hour"; seconds: 3600 }
                    ListElement { vi: "Tắt thông báo 4 giờ"; en: "Mute for 4 hours"; seconds: 14400 }
                    ListElement { vi: "Tắt đến 8 giờ sáng"; en: "Mute until 8 AM"; seconds: -2 }
                    ListElement { vi: "Tắt cho đến khi mở lại"; en: "Mute until I turn it back on"; seconds: -1 }
                }
                Repeater {
                    model: convMenu.opened ? muteOptionModel : null
                    ZMenuRow {
                        required property string vi
                        required property string en
                        required property int seconds
                        visible: menus.menuConvMuted !== true
                        icon: "bell_off"
                        label: I18n.t(vi, en)
                        onTriggered: { ZaloClient.muteConversationFor(menus.menuConvId, seconds); convMenu.close(); }
                    }
                }
                ZMenuDivider {
                    visible: ZaloClient.labels.loaded
                }
                ZMenuRow {
                    id: labelParentRow
                    visible: ZaloClient.labels.loaded
                    icon: "label"
                    label: I18n.t("Phân loại", "Label")
                    hasSubmenu: true
                    onTriggered: menus.openLabelSubMenu()
                    HoverHandler {
                        id: labelParentHover
                        onHoveredChanged: {
                            if (hovered) menus.openLabelSubMenu();
                            else labelSubMenu.scheduleClose();
                        }
                    }
                }
                ZMenuDivider { visible: ZaloClient.splitPriorityInbox }
                ZMenuRow {
                    visible: ZaloClient.splitPriorityInbox
                    readonly property bool archived: (menus.menuRevision >= 0 && ZaloClient.isConversationArchived(menus.menuConvId))
                    icon: "archive"
                    label: archived ? I18n.t("Đưa về hội thoại chính", "Move back to main chats")
                                    : I18n.t("Chuyển vào Hội thoại khác", "Move to Other conversations")
                    onTriggered: { ZaloClient.archiveConversation(menus.menuConvId, !archived); convMenu.close(); }
                }
                ZMenuRow {
                    readonly property bool hidden: (menus.menuRevision >= 0 && ZaloClient.isConversationHidden(menus.menuConvId))
                    visible: hidden || (menus.menuRevision >= 0 && ZaloClient.canHideConversation(menus.menuConvId))
                    icon: hidden ? "eye" : "eye_off"
                    label: hidden ? I18n.t("Bỏ ẩn trò chuyện", "Unhide conversation")
                                  : I18n.t("Ẩn trò chuyện", "Hide conversation")
                    onTriggered: {
                        const id = menus.menuConvId;
                        const bypass = !!menus.menuConvRevealed || id === ZaloClient.currentConversationId;
                        convMenu.close();
                        ZaloClient.requestHiddenFlow(hidden ? "unhide" : "hide", id, bypass);
                    }
                }
                ZMenuDivider {}
                ZMenuRow {
                    icon: "trash"
                    danger: true
                    label: I18n.t("Xóa hội thoại", "Delete conversation")
                    onTriggered: { convMenu.close(); deleteConfirm.open(); }
                }
            }
        }
    }

    ZConfirmDialog {
        id: deleteConfirm
        maxWidth: 340
        danger: true
        title: I18n.t("Xóa hội thoại", "Delete conversation")
        okText: I18n.t("Xóa", "Delete")
        ZText {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: I18n.t("Toàn bộ tin nhắn của hội thoại này sẽ bị xóa ở phía bạn trên mọi thiết bị. Người kia vẫn giữ tin nhắn.",
                         "All messages of this conversation will be deleted for you on every device. The other side keeps them.")
        }
        onAccepted: ZaloClient.deleteConversationWithUndo(menus.menuConvId)
    }
}

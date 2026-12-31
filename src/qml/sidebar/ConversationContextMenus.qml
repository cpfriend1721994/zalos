pragma ComponentBehavior: Bound
import QtQuick
import Zalos

Item {
    id: menus
    readonly property real menuHeightLimit: Math.max(Theme.dp(140), menus.height - Theme.dp(24))
    property ConversationSelection selection: null
    property string menuHitMsgId: ""
    property string menuHitConvId: ""
    property string menuHitText: ""

    function openConvMenu(id: string, pinned: bool, muted: bool, unread: bool, labelId: int,
                          revealed: bool, px: real, py: real): void {
        ZaloClient.conversationActions.showMenuForRow(id, pinned, muted, unread, labelId, revealed);
        menus.popUp(convMenuLazy.ensure() as ZPopupMenu, px, py);
    }
    function openConvMenuForId(id: string, revealed: bool, px: real, py: real): void {
        ZaloClient.conversationActions.showMenuFor(id, revealed);
        menus.popUp(convMenuLazy.ensure() as ZPopupMenu, px, py);
    }
    function openBulkMenu(ids: list<string>, px: real, py: real): void {
        if (!ZaloClient.conversationActions.showBulkMenuFor(ids)) return;
        menus.popUp(bulkMenuLazy.ensure() as ZPopupMenu, px, py);
    }
    function openBulkMenuAt(ids: list<string>, anchor: Item): void {
        if (!ZaloClient.conversationActions.showBulkMenuFor(ids)) return;
        const menu = bulkMenuLazy.ensure() as ZPopupMenu;
        PopupPlacement.mapItemToOverlay(anchor, menus, 0, anchor.height + Theme.menuGap);
        menus.popUp(menu, PopupPlacement.mappedX, PopupPlacement.mappedY);
    }
    function openHitMenu(msgId: string, convId: string, text: string, px: real, py: real): void {
        menus.menuHitMsgId = msgId;
        menus.menuHitConvId = convId;
        menus.menuHitText = text;
        menus.popUp(hitMenuLazy.ensure() as ZPopupMenu, px, py);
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

    component ConversationMenu: ScrollMenu {
        id: conversationMenu
        required property ConversationMenuModel actions
        heightLimit: menus.menuHeightLimit
        ZActionRows { actions: conversationMenu.actions; owner: conversationMenu }
    }

    LazyPopup {
        id: hitMenuLazy
        destroyOnClose: true
        ConversationMenu {
            actions: ConversationMenuModel {
                menu: ConversationMenuModel.SearchHit
                msgId: menus.menuHitMsgId
                convId: menus.menuHitConvId
                text: menus.menuHitText
            }
        }
    }

    LazyPopup {
        id: convMenuLazy
        destroyOnClose: true
        ConversationMenu {
            actions: ConversationMenuModel {
                selection: menus.selection
                menu: ConversationMenuModel.Conversation
            }
        }
    }

    LazyPopup {
        id: bulkMenuLazy
        destroyOnClose: true
        ConversationMenu {
            objectName: "bulkConversationMenu"
            actions: ConversationMenuModel {
                selection: menus.selection
                menu: ConversationMenuModel.Bulk
            }
        }
    }
}

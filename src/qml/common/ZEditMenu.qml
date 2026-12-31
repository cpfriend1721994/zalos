pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ZPopupMenu {
    id: menu
    required property Item target
    required property EditMenuModel actions

    parent: ZOverlay.overlay

    function openAt(p: point): void {
        const overlay = ZOverlay.overlay;
        if (overlay === null) return;
        PopupPlacement.placeMenuAtItem(menu, menu.target, overlay, p.x, p.y);
        menu.open();
    }

    contentItem: ColumnLayout {
        spacing: Theme.dp(2)
        ZActionRows { actions: menu.actions; owner: menu }
    }
}

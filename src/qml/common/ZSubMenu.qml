pragma ComponentBehavior: Bound
import QtQuick
import Zalos

ZHoverMenu {
    id: subMenu
    property MenuRowItem row: null
    property ZPopupMenu owner: null
    property ActionMenuModel actions: null

    function place(): void {
        const overlay = ZOverlay.overlay;
        if (overlay === null || subMenu.row === null || subMenu.owner === null) return;
        const overlap = -Theme.dp(4);
        PopupPlacement.placeSubMenuAt(subMenu, subMenu.owner.background, subMenu.row, overlay, overlap);
    }
    function show(): void {
        subMenu.place();
        if (subMenu.opened) return;
        subMenu.open();
        subMenu.place();
    }

    parent: ZOverlay.overlay
    minMenuWidth: Theme.dp(subMenu.actions !== null ? subMenu.actions.submenuWidth : 200)
    triggerHovered: subMenu.row !== null && subMenu.row.hovered
    onWidthChanged: if (subMenu.opened) subMenu.place()
    onHeightChanged: if (subMenu.opened) subMenu.place()

    Connections {
        target: subMenu.owner
        function onAboutToHide(): void { subMenu.close(); }
    }
    Repeater {
        model: subMenu.actions
        ZMenuRow {
            id: choice
            required entry
            required property int index
            onTriggered: subMenu.actions.trigger(choice.index)
        }
    }
}

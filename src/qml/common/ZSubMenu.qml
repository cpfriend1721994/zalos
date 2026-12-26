pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Templates as T
import Zalos

ZHoverMenu {
    id: subMenu
    property MenuRowItem row: null
    property ZPopupMenu owner: null

    function place(): void {
        const overlay = T.Overlay.overlay;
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

    parent: T.Overlay.overlay
    triggerHovered: subMenu.row !== null && subMenu.row.hovered
    onWidthChanged: if (subMenu.opened) subMenu.place()
    onHeightChanged: if (subMenu.opened) subMenu.place()

    Connections {
        target: subMenu.owner
        function onAboutToHide(): void { subMenu.close(); }
    }
}

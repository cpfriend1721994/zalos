pragma ComponentBehavior: Bound
import QtQuick
import Zalos

ZPopup {
    id: menu
    readonly property bool sheet: InputActivity.touchActive && ZOverlay.overlay !== null && ZOverlay.overlay.width < Theme.dp(600)
    property real minMenuWidth: Theme.dp(200)
    property real maxMenuWidth: Theme.dp(360)
    property real sideOffset: -1
    property ZPopupBase activeSubmenu: null
    readonly property real widthLimit: menu.sideOffset >= 0 && ZOverlay.overlay !== null
        ? Math.min(menu.maxMenuWidth, Math.max(menu.minMenuWidth, ZOverlay.overlay.width - menu.sideOffset - Theme.dp8))
        : menu.maxMenuWidth
    readonly property real standardWidth: Math.min(menu.maxMenuWidth,
                                                   Math.max(menu.minMenuWidth, Math.ceil(menu.implicitContentWidth) + menu.leftPadding + menu.rightPadding))
    width: menu.sheet ? Math.min(menu.standardWidth, ZOverlay.overlay.width - Theme.dp16)
                      : Math.min(menu.widthLimit, menu.standardWidth)
    padding: menu.sheet ? Theme.dp10 : Theme.dp6
    margins: Theme.dp8
    docked: menu.sheet
    closePolicy: ZPopupBase.CloseOnEscape | ZPopupBase.CloseOnPressOutside
    property double hiddenAt: 0
    onAboutToHide: menu.hiddenAt = TextUtils.nowMs()
    function toggle(): void {
        if (menu.opened) menu.close();
        else if (TextUtils.nowMs() - menu.hiddenAt > 300) menu.open();
    }
    function switchSubmenu(next: ZPopupBase): void {
        if (menu.activeSubmenu !== null && menu.activeSubmenu !== next) menu.activeSubmenu.close();
        menu.activeSubmenu = next;
    }
}

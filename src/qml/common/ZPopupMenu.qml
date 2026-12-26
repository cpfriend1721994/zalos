pragma ComponentBehavior: Bound
import QtQuick.Templates as T
import QtQuick
import Zalos

ZPopup {
    id: menu
    readonly property bool sheet: InputActivity.touchActive && T.Overlay.overlay !== null && T.Overlay.overlay.width < Theme.dp(600)
    implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset, implicitContentWidth + leftPadding + rightPadding)
    implicitHeight: Math.max(implicitBackgroundHeight + topInset + bottomInset, implicitContentHeight + topPadding + bottomPadding)
    property real cornerRadius: Theme.dp(8)
    property real minMenuWidth: Theme.dp(200)
    property real maxMenuWidth: Theme.dp(360)
    property real sideOffset: -1
    property T.Popup activeSubmenu: null
    readonly property real widthLimit: menu.sideOffset >= 0 && T.Overlay.overlay !== null
        ? Math.min(menu.maxMenuWidth, Math.max(menu.minMenuWidth, T.Overlay.overlay.width - menu.sideOffset - Theme.dp(8)))
        : menu.maxMenuWidth
    readonly property real standardWidth: Math.min(menu.maxMenuWidth,
                                                   Math.max(menu.minMenuWidth, Math.ceil(implicitContentWidth) + leftPadding + rightPadding))
    width: menu.sheet ? Math.min(menu.standardWidth, T.Overlay.overlay.width - Theme.dp(16))
                      : Math.min(menu.widthLimit, menu.standardWidth)
    padding: menu.sheet ? Theme.dp(10) : Theme.dp(6)
    margins: Theme.dp(8)
    closePolicy: T.Popup.CloseOnEscape | T.Popup.CloseOnPressOutside
    property double hiddenAt: 0
    onAboutToHide: menu.hiddenAt = TextUtils.nowMs()
    function toggle(): void {
        if (menu.opened) menu.close();
        else if (TextUtils.nowMs() - menu.hiddenAt > 300) menu.open();
    }
    function switchSubmenu(next: T.Popup): void {
        if (menu.activeSubmenu !== null && menu.activeSubmenu !== next) menu.activeSubmenu.close();
        menu.activeSubmenu = next;
    }
    background: ZSurface {
        border.color: ThemeManager.popupBorderColor
        Binding {
        target: menu
        property: "x"
        when: menu.sheet && T.Overlay.overlay !== null
        value: T.Overlay.overlay ? (T.Overlay.overlay.width - menu.width) / 2 : 0
    }
        Binding {
        target: menu
        property: "y"
        when: menu.sheet && T.Overlay.overlay !== null
        value: T.Overlay.overlay ? T.Overlay.overlay.height - menu.height - Theme.dp(8) : 0
    }
        radius: menu.cornerRadius
    }
}

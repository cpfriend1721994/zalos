import QtQuick.Templates as T
import QtQuick
import Zalos

ZPopup {
    id: menu
    implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset, implicitContentWidth + leftPadding + rightPadding)
    implicitHeight: Math.max(implicitBackgroundHeight + topInset + bottomInset, implicitContentHeight + topPadding + bottomPadding)
    property real cornerRadius: Theme.dp(8)
    property real minMenuWidth: Theme.dp(200)
    property real maxMenuWidth: Theme.dp(360)
    width: Math.min(maxMenuWidth, Math.max(minMenuWidth, Math.ceil(implicitContentWidth) + leftPadding + rightPadding))
    padding: Theme.dp(6)
    margins: Theme.dp(8)
    closePolicy: T.Popup.CloseOnEscape | T.Popup.CloseOnPressOutside
    property double hiddenAt: 0
    onAboutToHide: menu.hiddenAt = TextUtils.nowMs()
    function toggle(): void {
        if (menu.opened) menu.close();
        else if (TextUtils.nowMs() - menu.hiddenAt > 300) menu.open();
    }
    background: Rectangle {
        color: ThemeManager.surfaceColor
        radius: menu.cornerRadius
        border.color: ThemeManager.borderColor
        border.width: 1
    }
}

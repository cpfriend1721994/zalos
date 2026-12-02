import QtQuick
import QtQuick.Controls.Basic
import Zalos

Popup {
    id: menu
    property real cornerRadius: Theme.dp(8)
    padding: Theme.dp(6)
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
    background: Rectangle {
        color: ThemeManager.surfaceColor
        radius: menu.cornerRadius
        border.color: ThemeManager.borderColor
        border.width: 1
    }
}

import QtQuick
import QtQuick.Templates as T
import Zalos

T.Popup {
    id: popup
    padding: Theme.dp(12)
    background: Rectangle {
        color: ThemeManager.surfaceColor
        radius: Theme.dp(8)
        border.color: ThemeManager.borderColor
        border.width: 1
    }
}

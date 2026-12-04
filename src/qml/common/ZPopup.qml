import QtQuick
import QtQuick.Templates as T
import Zalos

T.Popup {
    id: popup
    implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset, implicitContentWidth + leftPadding + rightPadding)
    implicitHeight: Math.max(implicitBackgroundHeight + topInset + bottomInset, implicitContentHeight + topPadding + bottomPadding)
    padding: Theme.dp(12)
    background: Rectangle {
        color: ThemeManager.surfaceColor
        radius: Theme.dp(8)
        border.color: ThemeManager.borderColor
        border.width: 1
    }
}

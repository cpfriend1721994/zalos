pragma ComponentBehavior: Bound
import QtQuick
import Zalos

ZIconButton {
    id: button
    property bool activeDanger: false
    property bool activeAccent: false
    property int diameter: Theme.dp(32)
    width: button.diameter
    height: button.diameter
    opacity: button.enabled ? 1.0 : 0.4
    overlayStyle: false
    color: button.activeDanger
        ? ThemeManager.badgeColor
        : (button.activeAccent ? Theme.zaloBlueLight : ThemeManager.surfaceColor)
    hoverColor: button.activeDanger
        ? "#FF5648"
        : (button.activeAccent ? Theme.zaloBlueLight : ThemeManager.controlFillHoverColor)
    borderColor: button.activeDanger
        ? Theme.clearColor
        : (button.activeAccent ? Theme.zaloBlue : ThemeManager.controlBorderColor)
    borderWidth: 1
    iconSize: 16
    iconColor: button.activeDanger
        ? Theme.textOnColor
        : (button.activeAccent ? Theme.zaloBlueTonalText : ThemeManager.textColor)
    tooltipDelay: 400
}

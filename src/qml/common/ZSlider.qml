import QtQuick
import QtQuick.Templates as T
import Zalos

T.Slider {
    id: control
    implicitWidth: Theme.dp(160)
    implicitHeight: Theme.dp(24)

    background: Rectangle {
        id: groove
        x: control.leftPadding
        y: control.topPadding + control.availableHeight / 2 - height / 2
        width: control.availableWidth
        height: Theme.dp(4)
        radius: height / 2
        color: ThemeManager.controlBorderColor

        Rectangle {
            width: control.visualPosition * groove.width
            height: groove.height
            radius: height / 2
            color: ThemeManager.accentColor
        }
    }

    handle: Rectangle {
        x: control.leftPadding + control.visualPosition * (control.availableWidth - width)
        y: control.topPadding + control.availableHeight / 2 - height / 2
        implicitWidth: Theme.dp(16)
        implicitHeight: Theme.dp(16)
        radius: width / 2
        color: ThemeManager.surfaceColor
        border.color: ThemeManager.borderColor
        border.width: 1
    }
}

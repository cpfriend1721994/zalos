pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Templates as T
import Zalos

T.BusyIndicator {
    id: control
    implicitWidth: Theme.dp(24)
    implicitHeight: Theme.dp(24)

    contentItem: BusyArcItem {
        id: arc
        color: ThemeManager.accentColor
        strokeWidth: Theme.dp(2)
        RotationAnimator on rotation {
            from: 0
            to: 360
            duration: 900
            loops: Animation.Infinite
            running: control.running && control.visible && UiWindow.showing
        }
    }
}

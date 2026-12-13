import QtQuick
import QtQuick.Templates as T
import Zalos

T.ScrollBar {
    id: control
    readonly property bool touch: InputActivity.touchActive
    implicitWidth: control.touch ? Theme.dp(14) : Theme.dp(8)
    implicitHeight: control.touch ? Theme.dp(14) : Theme.dp(8)
    minimumSize: 0.04
    padding: Theme.dp(1)

    contentItem: Rectangle {
        implicitWidth: control.touch ? Theme.dp(12) : Theme.dp(6)
        implicitHeight: control.touch ? Theme.dp(12) : Theme.dp(6)
        radius: Math.min(width, height) / 2
        color: control.pressed ? ThemeManager.secondaryTextColor : ThemeManager.controlBorderColor
        opacity: 0.0

        states: State {
            name: "shown"
            when: control.size < 1.0 && (control.pressed || control.active || control.policy === T.ScrollBar.AlwaysOn)
            PropertyChanges { control.contentItem.opacity: 0.75 }
        }

        transitions: Transition {
            from: "shown"
            SequentialAnimation {
                PauseAnimation { duration: control.touch ? 900 : 450 }
                NumberAnimation { target: control.contentItem; duration: 200; property: "opacity"; to: 0.0 }
            }
        }
    }
}

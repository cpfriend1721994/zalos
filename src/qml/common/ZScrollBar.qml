import QtQuick
import QtQuick.Templates as T
import Zalos

T.ScrollBar {
    id: control
    implicitWidth: Theme.dp(8)
    implicitHeight: Theme.dp(8)
    minimumSize: 0.04
    padding: Theme.dp(1)

    contentItem: Rectangle {
        implicitWidth: Theme.dp(6)
        implicitHeight: Theme.dp(6)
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
                PauseAnimation { duration: 450 }
                NumberAnimation { target: control.contentItem; duration: 200; property: "opacity"; to: 0.0 }
            }
        }
    }
}

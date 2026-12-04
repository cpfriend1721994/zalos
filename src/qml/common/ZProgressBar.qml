import QtQuick
import QtQuick.Templates as T
import Zalos

T.ProgressBar {
    id: control
    implicitWidth: Theme.dp(200)
    implicitHeight: Theme.dp(6)

    background: Rectangle {
        radius: height / 2
        color: ThemeManager.controlBorderColor
    }

    contentItem: Item {
        Rectangle {
            width: control.visualPosition * parent.width
            height: parent.height
            radius: height / 2
            color: ThemeManager.accentColor
        }
    }
}

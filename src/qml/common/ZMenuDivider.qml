pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Rectangle {
    antialiasing: true
    Layout.fillWidth: true
    Layout.preferredHeight: 1
    Layout.topMargin: Theme.dp(3)
    Layout.bottomMargin: Theme.dp(3)
    implicitHeight: 1
    color: ThemeManager.popupBorderColor
}

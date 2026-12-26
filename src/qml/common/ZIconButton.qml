pragma ComponentBehavior: Bound
import QtQuick
import Zalos

IconButtonItem {
    id: root

    property string tooltip: ""
    property int tooltipDelay: 350

    Accessible.role: Accessible.Button
    Accessible.name: root.tooltip !== "" ? root.tooltip : root.iconName
    Accessible.focusable: true
    Accessible.onPressAction: root.click()

    Loader {
        anchors.fill: root
        active: root.hovered && root.tooltip !== ""
        sourceComponent: ZTip {
            shown: true
            openDelay: root.tooltipDelay
            text: root.tooltip
        }
    }
}

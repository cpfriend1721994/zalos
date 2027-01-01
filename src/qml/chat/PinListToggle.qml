pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ZTile {
    id: pinToggle
    property bool expanded: false
    Layout.preferredHeight: 26
    radius: 4
    borderWidth: 1
    leftAligned: true
    leftInset: 10
    rightInset: 24
    fontPx: Theme.fontCaption

    ZIcon {
        anchors.right: pinToggle.right
        anchors.rightMargin: 6
        anchors.verticalCenter: pinToggle.verticalCenter
        name: "chevron_down"
        rotation: pinToggle.expanded ? 180 : 0
        size: 16
        color: ThemeManager.iconColor
    }
}

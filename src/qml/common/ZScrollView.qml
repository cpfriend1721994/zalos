pragma ComponentBehavior: Bound
import QtQuick
import Zalos

Flickable {
    id: control
    default property alias scrollData: innerItem.data
    readonly property real availableWidth: control.width
    clip: true
    boundsBehavior: Flickable.StopAtBounds
    contentWidth: Math.max(control.width, innerItem.childrenRect.width)
    contentHeight: innerItem.childrenRect.height

    Item {
        id: innerItem
        width: control.width
        height: childrenRect.height
    }

    ZScroll.vertical: ZScrollBar {}
    ZScroll.horizontal: ZScrollBar {}
}

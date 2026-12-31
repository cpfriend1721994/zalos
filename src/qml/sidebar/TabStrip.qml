pragma ComponentBehavior: Bound
import QtQuick
import Zalos

Flickable {
    id: strip
    default property alias entries: tabRow.data
    property alias row: tabRow
    property alias spacing: tabRow.spacing
    implicitHeight: tabRow.implicitHeight + Theme.dp(4)
    clip: true
    contentWidth: tabRow.implicitWidth
    contentHeight: strip.height
    flickableDirection: Flickable.HorizontalFlick
    boundsBehavior: Flickable.StopAtBounds
    interactive: strip.contentWidth > strip.width

    Row {
        id: tabRow
        height: strip.height
    }
}

pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Rectangle {
    id: groupCard
    default property alias rows: groupColumn.data
    property alias spacing: groupColumn.spacing
    property real padding: 0
    property real leftPadding: groupCard.padding
    property real rightPadding: groupCard.padding
    property real verticalPadding: groupCard.padding > 0 ? groupCard.padding : Theme.dp(4)

    Layout.fillWidth: true
    implicitHeight: groupColumn.implicitHeight + groupCard.verticalPadding * 2
    radius: Theme.radiusMedium
    color: ThemeManager.cardBackgroundColor

    ColumnLayout {
        id: groupColumn
        anchors.left: groupCard.left
        anchors.right: groupCard.right
        anchors.verticalCenter: groupCard.verticalCenter
        anchors.leftMargin: groupCard.leftPadding
        anchors.rightMargin: groupCard.rightPadding
        spacing: 0
    }
}

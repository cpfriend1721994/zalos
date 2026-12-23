pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Rectangle {
    id: groupCard
    default property alias rows: groupColumn.data

    Layout.fillWidth: true
    implicitHeight: groupColumn.implicitHeight + Theme.dp(8)
    radius: Theme.radiusMedium
    color: ThemeManager.cardBackgroundColor

    ColumnLayout {
        id: groupColumn
        anchors.left: groupCard.left
        anchors.right: groupCard.right
        anchors.verticalCenter: groupCard.verticalCenter
        spacing: 0
    }
}

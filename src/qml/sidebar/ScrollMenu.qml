pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ZPopupMenu {
    id: scrollMenu
    required property real heightLimit
    default property alias rows: rowColumn.data
    height: Math.min(rowColumn.implicitHeight + scrollMenu.topPadding + scrollMenu.bottomPadding, scrollMenu.heightLimit)
    contentItem: Flickable {
        id: rowFlick
        implicitWidth: rowColumn.implicitWidth
        clip: true
        contentWidth: rowFlick.width
        contentHeight: rowColumn.implicitHeight
        boundsBehavior: Flickable.StopAtBounds

        ColumnLayout {
            id: rowColumn
            width: rowFlick.contentItem.width
            spacing: Theme.dp(2)
        }
    }
}

pragma ComponentBehavior: Bound
import QtQuick.Layouts
import Zalos

ZPopupMenu {
    id: menu
    required property ActionMenuModel actions
    readonly property bool empty: menu.actions.count === 0

    contentItem: ColumnLayout {
        spacing: Theme.dp2
        ZActionRows { actions: menu.actions; owner: menu }
    }
}

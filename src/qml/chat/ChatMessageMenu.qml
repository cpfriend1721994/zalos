pragma ComponentBehavior: Bound
import QtQuick.Layouts
import Zalos

ZPopupMenu {
    id: messageMenu
    required property MessageMenuModel actions
    readonly property bool empty: messageMenu.actions.count === 0

    contentItem: ColumnLayout {
        spacing: Theme.dp(2)
        ZActionRows { actions: messageMenu.actions; owner: messageMenu }
    }
}

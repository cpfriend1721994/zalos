pragma ComponentBehavior: Bound
import QtQuick
import Zalos

Repeater {
    id: rows
    required property ActionMenuModel actions
    required property ZPopupMenu owner
    readonly property Component submenu: Component {
        ZSubMenu {}
    }
    model: rows.actions

    ZMenuRow {
        id: row
        required entry
        required property int index
        property ZSubMenu submenuItem: null

        function openSubmenu(): void {
            if (row.submenuItem === null)
                row.submenuItem = rows.actions.createSubmenu(row.index, rows.submenu, row, rows.owner) as ZSubMenu;
            if (row.submenuItem === null) return;
            rows.owner.switchSubmenu(row.submenuItem);
            row.submenuItem.show();
        }

        onTriggered: {
            if (row.hasSubmenu) row.openSubmenu();
            else rows.actions.trigger(row.index);
        }
        onHoveredChanged: if (row.hovered && row.hasSubmenu && rows.owner.opened) row.openSubmenu()
    }
}

pragma ComponentBehavior: Bound
import QtQuick
import Zalos

ZMenuRow {
    id: subMenuRow
    property ZPopupMenu owner: null
    property Component submenu: null
    property ZSubMenu submenuItem: null
    property bool hoverOpens: true

    function openSubmenu(): void {
        if (subMenuRow.owner === null) return;
        if (subMenuRow.submenuItem === null) {
            const created = subMenuRow.submenu.createObject(subMenuRow) as ZSubMenu;
            if (created === null) return;
            created.row = subMenuRow;
            created.owner = subMenuRow.owner;
            subMenuRow.submenuItem = created;
        }
        subMenuRow.owner.switchSubmenu(subMenuRow.submenuItem);
        subMenuRow.submenuItem.show();
    }

    hasSubmenu: true
    onTriggered: subMenuRow.openSubmenu()
    onHoveredChanged: if (subMenuRow.hovered && subMenuRow.hoverOpens) subMenuRow.openSubmenu()
}

pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ZPopupMenu {
    id: hoverMenu
    property bool triggerHovered: false
    property bool closeOnLeave: true
    default property alias rows: rowColumn.data

    function scheduleClose(): void {
        if (hoverMenu.closeOnLeave) leaveTimer.restart();
    }
    onTriggerHoveredChanged: if (!hoverMenu.triggerHovered) hoverMenu.scheduleClose()

    ZHoverCloseTimer {
        id: leaveTimer
        triggerHovered: hoverMenu.triggerHovered
        menuHovered: menuHover.hovered
        onCloseRequested: hoverMenu.close()
    }

    contentItem: ColumnLayout {
        id: rowColumn
        spacing: Theme.dp(2)
        HoverHandler {
            id: menuHover
            onHoveredChanged: if (!menuHover.hovered) hoverMenu.scheduleClose()
        }
    }
}

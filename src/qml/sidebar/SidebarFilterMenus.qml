pragma ComponentBehavior: Bound
import QtQuick
import Zalos

ScrollMenu {
    id: typeFilterMenu
    objectName: "typeFilterMenu"
    required property string filterMode
    required property bool triggerHovered
    required property real maxWidth

    function scheduleClose(): void {
        filterLeaveTimer.restart();
    }

    width: Math.max(Theme.dp(200), Math.min(typeFilterMenu.maxWidth, typeFilterMenu.implicitContentWidth + typeFilterMenu.leftPadding + typeFilterMenu.rightPadding))

    ZHoverCloseTimer {
        id: filterLeaveTimer
        triggerHovered: typeFilterMenu.triggerHovered
        menuHovered: filterMenuHover.hovered
        onCloseRequested: typeFilterMenu.close()
    }
    HoverHandler {
        id: filterMenuHover
        parent: typeFilterMenu.contentItem
        onHoveredChanged: if (!filterMenuHover.hovered) typeFilterMenu.scheduleClose()
    }
    ZActionRows {
        owner: typeFilterMenu
        actions: ShellMenuModel {
            menu: typeFilterMenu.filterMode === "label" ? ShellMenuModel.LabelFilter : ShellMenuModel.TypeFilter
        }
    }
}

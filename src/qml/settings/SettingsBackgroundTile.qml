pragma ComponentBehavior: Bound
import QtQuick
import Zalos

Rectangle {
    id: tile
    property string label: ""
    property bool selected: false
    property bool removable: false
    property bool showBubbles: true
    default property alias backdrop: backdropSlot.data
    signal chosen()
    signal removeRequested()

    width: Theme.dp(76)
    height: Theme.dp(52)
    radius: Theme.dp(8)
    color: ThemeManager.chatBackgroundColor
    Accessible.role: Accessible.RadioButton
    Accessible.name: tile.label
    Accessible.checkable: true
    Accessible.checked: tile.selected
    Accessible.onPressAction: tile.chosen()

    HoverHandler { id: tileHover }

    Item {
        id: backdropSlot
        anchors.fill: parent
    }

    Rectangle {
        visible: tile.showBubbles
        x: Theme.dp(8)
        y: Theme.dp(12)
        width: Theme.dp(32)
        height: Theme.dp(10)
        radius: Theme.dp(4)
        color: ThemeManager.chatBubbleTheir
    }

    Rectangle {
        visible: tile.showBubbles
        objectName: "tileOwnBubble"
        x: ZaloClient.settings.ownMessageSide === "left" ? Theme.dp(8) : tile.width - width - Theme.dp(8)
        y: Theme.dp(29)
        width: Theme.dp(28)
        height: Theme.dp(10)
        radius: Theme.dp(4)
        color: ThemeManager.chatBubbleMine
    }

    Rectangle {
        anchors.fill: parent
        radius: tile.radius
        color: "transparent"
        border.width: tile.selected ? 2 : 1
        border.color: tile.selected || tileMouse.containsMouse ? Theme.zaloBlue : ThemeManager.borderColor
    }

    MouseArea {
        id: tileMouse
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: tile.chosen()
    }

    ZLazyTip {
        host: tile
        shown: tileMouse.containsMouse
        openDelay: 400
        text: tile.label
    }

    Rectangle {
        id: removeBadge
        objectName: "backgroundRemoveBadge"
        visible: tile.removable && (tile.selected || tileHover.hovered)
        x: tile.width - width + Theme.dp(6)
        y: -Theme.dp(6)
        width: Theme.dp(20)
        height: Theme.dp(20)
        radius: width / 2
        color: removeMouse.containsMouse ? Theme.badgeRed : ThemeManager.cardBackgroundColor
        border.width: 1
        border.color: removeMouse.containsMouse ? Theme.badgeRed : ThemeManager.borderColor
        Accessible.role: Accessible.Button
        Accessible.name: I18n.t("Bỏ ảnh", "Remove image")
        Accessible.onPressAction: tile.removeRequested()

        ZIcon {
            anchors.centerIn: parent
            name: "close"
            size: 12
            color: removeMouse.containsMouse ? "#FFFFFF" : ThemeManager.textColor
        }

        MouseArea {
            id: removeMouse
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: tile.removeRequested()
        }

        ZLazyTip {
            host: removeBadge
            shown: removeMouse.containsMouse
            openDelay: 400
            text: I18n.t("Bỏ ảnh", "Remove image")
        }
    }
}

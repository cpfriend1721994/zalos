pragma ComponentBehavior: Bound
import QtQuick
import Zalos

Rectangle {
    id: pill
    required property string reaction
    readonly property bool hovered: pillMouse.containsMouse
    property bool detailsOpen: false
    signal detailsRequested()

    objectName: "reactionPill"
    implicitHeight: 22
    implicitWidth: pillText.implicitWidth + 14
    radius: 11
    color: pill.hovered || pill.detailsOpen ? ThemeManager.inputFillHoverColor : Theme.reactionBackground
    border.color: ThemeManager.borderColor
    border.width: 1
    NumberAnimation on scale {
        from: 0.6
        to: 1
        duration: 260
        easing.type: Easing.OutBack
    }
    ZText {
        id: pillText
        anchors.centerIn: pill
        text: pill.reaction
        font.pixelSize: Theme.fontSmall
    }
    MouseArea {
        id: pillMouse
        anchors.fill: pill
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: pill.detailsRequested()
    }
    Timer {
        interval: 350
        running: pill.hovered && !pill.detailsOpen
        onTriggered: pill.detailsRequested()
    }
}

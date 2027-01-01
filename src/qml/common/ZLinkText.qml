pragma ComponentBehavior: Bound
import QtQuick
import Zalos

ZText {
    id: root
    property bool interactive: true
    property real hitMargin: 0
    readonly property bool hovered: mouse.containsMouse
    signal clicked()

    font.pixelSize: Theme.fontCaption
    font.underline: root.interactive && root.hovered
    color: Theme.linkColor
    Accessible.role: root.interactive ? Accessible.Link : Accessible.StaticText
    Accessible.name: root.text
    Accessible.onPressAction: if (root.interactive) root.clicked()

    MouseArea {
        id: mouse
        anchors.fill: parent
        anchors.margins: -root.hitMargin
        enabled: root.interactive
        hoverEnabled: true
        cursorShape: root.interactive ? Qt.PointingHandCursor : Qt.ArrowCursor
        onClicked: root.clicked()
    }
}

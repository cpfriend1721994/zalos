pragma ComponentBehavior: Bound
import QtQuick
import Zalos

Rectangle {
    id: root

    property string iconName: ""
    property int iconSize: 18
    property color iconColor: ThemeManager.textColor
    property string tooltip: ""
    property bool iconFilled: true
    property int tooltipDelay: 350
    property bool highlighted: false
    property bool pressTint: true
    property real pressedScale: 0.92
    property real hoverScale: 1.0
    readonly property bool pressed: mouse.pressed
    readonly property bool hovered: mouse.containsMouse

    signal clicked()
    signal pressStarted()

    width: Theme.dp(32)
    height: Theme.dp(32)
    implicitWidth: Theme.dp(32)
    implicitHeight: Theme.dp(32)
    radius: width / 2
    activeFocusOnTab: true
    border.width: root.activeFocus ? 2 : 0
    border.color: Theme.zaloBlue
    Keys.onReturnPressed: function(event: KeyEvent) {
        root.clicked();
        event.accepted = true;
    }
    Keys.onEnterPressed: function(event: KeyEvent) {
        root.clicked();
        event.accepted = true;
    }
    Keys.onSpacePressed: function(event: KeyEvent) {
        root.clicked();
        event.accepted = true;
    }
    color: {
        if (root.pressTint && mouse.pressed) return ThemeManager.selectedColor;
        return root.highlighted || mouse.containsMouse ? ThemeManager.hoverColor : ThemeManager.hoverClearColor;
    }
    scale: mouse.pressed ? root.pressedScale : (mouse.containsMouse ? root.hoverScale : 1.0)
    Behavior on scale {
        NumberAnimation {
            duration: root.hoverScale > 1.0 ? 120 : 100
            easing.type: root.hoverScale > 1.0 ? Easing.OutQuad : Easing.Linear
        }
    }

    Accessible.role: Accessible.Button
    Accessible.name: root.tooltip !== "" ? root.tooltip : root.iconName
    Accessible.focusable: true
    Accessible.onPressAction: root.clicked()

    ZIcon {
        anchors.centerIn: parent
        name: root.iconName
        size: root.iconSize
        color: root.iconColor
        filled: root.iconFilled
    }

    MouseArea {
        id: mouse
        readonly property real touchGrow: InputActivity.touchActive ? Math.max(0, Theme.dp(44) - root.width) / 2 : 0
        anchors.fill: parent
        anchors.margins: -mouse.touchGrow
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onPressed: root.pressStarted()
        onClicked: root.clicked()
        Loader {
            anchors.fill: parent
            active: mouse.containsMouse && root.tooltip !== ""
            sourceComponent: ZTip {
                shown: true
                openDelay: root.tooltipDelay
                text: root.tooltip
            }
        }
    }
}

pragma ComponentBehavior: Bound
import QtQuick
import Zalos

Item {
    id: control
    property real from: 0.0
    property real to: 1.0
    property real value: 0.0
    property real stepSize: 0.0
    property bool live: true
    property bool pressed: sliderMouse.pressed
    property real leftPadding: 0
    property real rightPadding: 0
    property real topPadding: 0
    property real bottomPadding: 0
    readonly property real availableWidth: Math.max(0, control.width - control.leftPadding - control.rightPadding)
    readonly property real availableHeight: Math.max(0, control.height - control.topPadding - control.bottomPadding)
    readonly property real position: control.to > control.from
        ? Math.max(0.0, Math.min(1.0, (control.value - control.from) / (control.to - control.from)))
        : 0.0
    readonly property real visualPosition: control.position
    property Item background: null
    property Item handle: null
    signal moved()

    implicitWidth: Theme.dp(160)
    implicitHeight: Theme.dp(24)

    function applyPoint(px: real): void {
        const next = UiActions.sliderValue(px - control.leftPadding, control.availableWidth, control.from, control.to,
                                           control.stepSize, control.value);
        if (next === control.value) return;
        control.value = next;
        control.moved();
    }

    function attachBackground(): void {
        if (control.background !== null) {
            control.background.parent = control;
            control.background.z = -1;
        }
    }
    function attachHandle(): void {
        if (control.handle !== null) {
            control.handle.parent = control;
            control.handle.z = 1;
        }
    }
    Component.onCompleted: {
        control.attachBackground();
        control.attachHandle();
    }
    onBackgroundChanged: control.attachBackground()
    onHandleChanged: control.attachHandle()

    Rectangle {
        id: defaultGroove
        visible: control.background === null
        x: control.leftPadding
        y: control.topPadding + control.availableHeight / 2 - height / 2
        width: control.availableWidth
        height: Theme.dp(4)
        radius: height / 2
        color: ThemeManager.controlBorderColor

        Rectangle {
            width: control.visualPosition * defaultGroove.width
            height: defaultGroove.height
            radius: height / 2
            color: ThemeManager.accentColor
        }
    }

    ZSurface {
        visible: control.handle === null
        z: 1
        x: control.leftPadding + control.visualPosition * (control.availableWidth - width)
        y: control.topPadding + control.availableHeight / 2 - height / 2
        width: Theme.dp(16)
        height: Theme.dp(16)
        radius: width / 2
    }

    MouseArea {
        id: sliderMouse
        anchors.fill: control
        z: 2
        cursorShape: Qt.PointingHandCursor
        preventStealing: true
        onPressed: function(mouse: MouseEvent): void { control.applyPoint(mouse.x); }
        onPositionChanged: function(mouse: MouseEvent): void { if (sliderMouse.pressed) control.applyPoint(mouse.x); }
    }
}

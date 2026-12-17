pragma ComponentBehavior: Bound
import QtQuick

Timer {
    id: timer
    required property bool triggerHovered
    required property bool menuHovered
    signal closeRequested()
    interval: 220
    onTriggered: {
        if (!timer.triggerHovered && !timer.menuHovered) timer.closeRequested();
    }
}

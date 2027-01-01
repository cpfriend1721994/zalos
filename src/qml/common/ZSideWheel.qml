pragma ComponentBehavior: Bound
import QtQuick
import Zalos

WheelHandler {
    id: sideWheel
    required property Flickable list
    readonly property real notch: Theme.dp(72)
    readonly property NumberAnimation glide: NumberAnimation {
        target: sideWheel.list
        property: "contentX"
        duration: 180 * Theme.motion
        easing.type: Easing.OutCubic
    }
    signal scrolled(real contentX)

    function goal(distance: real): real {
        const from = sideWheel.glide.running ? sideWheel.glide.to : sideWheel.list.contentX;
        return Math.max(0, Math.min(sideWheel.list.contentWidth - sideWheel.list.width, from + distance));
    }

    function glideBy(distance: real): void {
        const next = sideWheel.goal(distance);
        sideWheel.glide.stop();
        sideWheel.glide.to = next;
        sideWheel.glide.start();
        sideWheel.scrolled(next);
    }

    function slideBy(distance: real): void {
        const next = sideWheel.goal(distance);
        sideWheel.glide.stop();
        sideWheel.list.contentX = next;
        sideWheel.scrolled(next);
    }

    acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
    onWheel: function(event: WheelEvent): void {
        const pixels = event.pixelDelta.x + event.pixelDelta.y;
        if (pixels !== 0) sideWheel.slideBy(-pixels);
        else sideWheel.glideBy(-(event.angleDelta.x + event.angleDelta.y) / 120 * sideWheel.notch);
        event.accepted = true;
    }
}

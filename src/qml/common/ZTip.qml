pragma ComponentBehavior: Bound
import QtQuick
import Zalos

ZPopupBase {
    id: pop
    property string text: ""
    property bool shown: false
    property int openDelay: 0
    readonly property bool wantsOpen: pop.shown && pop.text !== "" && !InputActivity.touchActive

    x: Math.round(((pop.parent ? pop.parent.width : 0) - pop.width) / 2)
    y: -height - Theme.dp6
    closePolicy: ZPopupBase.NoAutoClose
    padding: Theme.dp8
    z: 99999
    background: ZSurface {
        border.color: ThemeManager.popupBorderColor
        radius: Theme.dp6
    }
    contentItem: ZText {
        text: pop.text
        font.pixelSize: Theme.fontCaption
        wrapMode: Text.Wrap
    }

    function show(ms: int): void {
        pop.open();
        hideTimer.interval = ms;
        hideTimer.restart();
    }

    onWantsOpenChanged: {
        openTimer.stop();
        if (pop.wantsOpen) openTimer.restart();
        else pop.close();
    }

    Component.onCompleted: {
        if (pop.wantsOpen) openTimer.restart();
    }

    Connections {
        target: InputActivity
        function onTouchActiveChanged(): void {
            if (!InputActivity.touchActive) return;
            openTimer.stop();
            pop.close();
        }
    }

    Timer {
        id: openTimer
        interval: pop.openDelay
        onTriggered: if (pop.wantsOpen) pop.open()
    }

    Timer {
        id: hideTimer
        onTriggered: pop.close()
    }
}

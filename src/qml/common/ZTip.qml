import QtQuick
import QtQuick.Templates as T
import Zalos

T.ToolTip {
    id: pop
    implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset, implicitContentWidth + leftPadding + rightPadding)
    implicitHeight: Math.max(implicitBackgroundHeight + topInset + bottomInset, implicitContentHeight + topPadding + bottomPadding)
    property bool shown: false
    property int openDelay: 0
    readonly property bool wantsOpen: pop.shown && pop.text !== "" && !InputActivity.touchActive

    x: Math.round(((parent ? parent.width : 0) - width) / 2)
    y: -height - Theme.dp(6)
    closePolicy: T.Popup.NoAutoClose
    padding: Theme.dp(8)
    background: Rectangle {
        color: ThemeManager.surfaceColor
        radius: Theme.dp(6)
        border.color: ThemeManager.borderColor
        border.width: 1
    }
    contentItem: Text {
        textFormat: Text.PlainText
        text: pop.text
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontCaption
        color: ThemeManager.textColor
        wrapMode: Text.Wrap
    }

    function show(ms: int): void {
        open();
        hideTimer.interval = ms;
        hideTimer.restart();
    }

    onShownChanged: {
        openTimer.stop();
        if (pop.wantsOpen) openTimer.restart();
        else close();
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

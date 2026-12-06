import QtQuick
import QtQuick.Templates as T
import Zalos

T.ToolTip {
    id: pop
    implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset, implicitContentWidth + leftPadding + rightPadding)
    implicitHeight: Math.max(implicitBackgroundHeight + topInset + bottomInset, implicitContentHeight + topPadding + bottomPadding)
    property bool shown: false
    property int openDelay: 0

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
        if (shown && text.length > 0) openTimer.restart();
        else close();
    }

    Component.onCompleted: {
        if (shown && text.length > 0) openTimer.restart();
    }

    Timer {
        id: openTimer
        interval: pop.openDelay
        onTriggered: if (pop.shown && pop.text.length > 0) pop.open()
    }

    Timer {
        id: hideTimer
        onTriggered: pop.close()
    }
}

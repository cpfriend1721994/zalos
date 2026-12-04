import QtQuick
import QtQuick.Templates as T
import Zalos

Item {
    id: tip
    property string text: ""
    property bool shown: false
    property int delay: 0

    visible: false
    width: 0
    height: 0

    function show(ms: int): void {
        pop.open();
        hideTimer.interval = ms;
        hideTimer.restart();
    }

    onShownChanged: {
        openTimer.stop();
        if (shown && text.length > 0) openTimer.restart();
        else pop.close();
    }

    Timer {
        id: openTimer
        interval: tip.delay
        onTriggered: if (tip.shown && tip.text.length > 0) pop.open()
    }

    Timer {
        id: hideTimer
        onTriggered: pop.close()
    }

    T.ToolTip {
        id: pop
        parent: tip.parent
        x: Math.round(((tip.parent ? tip.parent.width : 0) - width) / 2)
        y: -height - Theme.dp(6)
        text: tip.text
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
    }
}

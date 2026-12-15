import QtQuick
import QtQuick.Templates as T
import Zalos

T.BusyIndicator {
    id: control
    implicitWidth: Theme.dp(24)
    implicitHeight: Theme.dp(24)

    contentItem: Canvas {
        id: arc
        anchors.fill: parent
        onPaint: {
            const ctx = getContext("2d");
            ctx.reset();
            const w = Theme.dp(2);
            ctx.lineWidth = w;
            ctx.lineCap = "round";
            ctx.strokeStyle = ThemeManager.accentColor;
            ctx.beginPath();
            ctx.arc(width / 2, height / 2, Math.min(width, height) / 2 - w / 2, 0, Math.PI * 1.5);
            ctx.stroke();
        }
        onWidthChanged: requestPaint()
        onHeightChanged: requestPaint()
        RotationAnimator on rotation {
            from: 0
            to: 360
            duration: 900
            loops: Animation.Infinite
            running: control.running && control.visible && UiWindow.showing
        }
        Connections {
            target: ThemeManager
            function onThemeColorsChanged(): void { arc.requestPaint(); }
        }
    }
}

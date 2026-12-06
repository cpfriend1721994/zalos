pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import Zalos

Rectangle {
    id: root
    property list<bool> modules: []
    property int dim: 0
    property int quietZone: 2
    property bool zoomable: false
    property string zoomCaption: ""
    readonly property int moduleCount: root.modules.length

    implicitWidth: Theme.dp(96)
    implicitHeight: implicitWidth
    color: "#FFFFFF"
    radius: Theme.dp(4)

    onModulesChanged: canvas.requestPaint()
    onDimChanged: canvas.requestPaint()

    Canvas {
        id: canvas
        anchors.fill: parent
        anchors.margins: Theme.dp(4)
        onPaint: {
            const ctx = getContext("2d");
            ctx.reset();
            ctx.fillStyle = "#FFFFFF";
            ctx.fillRect(0, 0, width, height);
            const n = root.dim;
            if (n <= 0 || root.moduleCount < n * n) return;
            const cell = width / (n + root.quietZone * 2);
            ctx.fillStyle = "#000000";
            for (let y = 0; y < n; ++y) {
                for (let x = 0; x < n; ++x) {
                    if (root.modules[y * n + x]) {
                        ctx.fillRect((x + root.quietZone) * cell, (y + root.quietZone) * cell, cell + 0.5, cell + 0.5);
                    }
                }
            }
        }
    }

    MouseArea {
        anchors.fill: parent
        enabled: root.zoomable && root.dim > 0
        cursorShape: Qt.PointingHandCursor
        onClicked: zoomLoader.active = true
    }

    Loader {
        id: zoomLoader
        active: false
        sourceComponent: Component {
            ZPopup {
                id: zoom
                parent: T.Overlay.overlay
                anchors.centerIn: parent
                modal: true
                padding: Theme.dp(20)
                closePolicy: T.Popup.CloseOnEscape | T.Popup.CloseOnPressOutside
                onClosed: zoomLoader.active = false
                Component.onCompleted: {
                    zoom.open();
                    zoomCanvas.requestPaint();
                }

                background: Rectangle {
                    radius: Theme.dp(16)
                    color: ThemeManager.surfaceColor
                    border.color: ThemeManager.borderColor
                    border.width: 1
                }

                contentItem: ColumnLayout {
                    spacing: Theme.dp(12)
                    Text {
                        Layout.alignment: Qt.AlignHCenter
                        visible: root.zoomCaption.length > 0
                        textFormat: Text.PlainText
                        text: root.zoomCaption
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontSubtitle
                        font.weight: Font.DemiBold
                        color: ThemeManager.textColor
                    }
                    Canvas {
                        id: zoomCanvas
                        Layout.alignment: Qt.AlignHCenter
                        implicitWidth: Theme.dp(300)
                        implicitHeight: implicitWidth
                        onPaint: {
                            const ctx = getContext("2d");
                            ctx.reset();
                            ctx.fillStyle = "#FFFFFF";
                            ctx.fillRect(0, 0, width, height);
                            const n = root.dim;
                            if (n <= 0 || root.moduleCount < n * n) return;
                            const cell = width / (n + 3 * 2);
                            ctx.fillStyle = "#000000";
                            for (let y = 0; y < n; ++y) {
                                for (let x = 0; x < n; ++x) {
                                    if (root.modules[y * n + x]) {
                                        ctx.fillRect((x + 3) * cell, (y + 3) * cell, cell + 0.5, cell + 0.5);
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}

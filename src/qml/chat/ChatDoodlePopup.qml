pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import Zalos

ZPopup {
    id: doodlePopup
    objectName: "doodlePopup"
    signal doodleReady(string filePath)
    readonly property AnnotationStrokes strokes: AnnotationStrokes {}
    readonly property int strokeCount: doodlePopup.strokes.count
    property AnnotationStroke currentStroke: null
    property string penColor: "#FF3B30"
    property bool failed: false

    function undoStroke(): void {
        doodlePopup.strokes.removeLast();
        doodleCanvas.requestPaint();
    }
    function clearStrokes(): void {
        doodlePopup.strokes.clear();
        doodleCanvas.requestPaint();
    }
    function finishDoodle(result: var): void {
        const path = ZaloClient.doodleTempPath();
        if (result.saveToFile(path)) {
            doodlePopup.failed = false;
            doodlePopup.doodleReady(path);
            doodlePopup.close();
        } else {
            doodlePopup.failed = true;
        }
    }

    onClosed: {
        doodlePopup.currentStroke = null;
        doodlePopup.failed = false;
        doodlePopup.clearStrokes();
    }
    margins: Theme.dp(8)
    width: Theme.dp(500)
    padding: Theme.dp(12)
    modal: true
    focus: true
    closePolicy: T.Popup.CloseOnEscape | T.Popup.CloseOnPressOutside
    anchors.centerIn: parent

    background: Rectangle {
        color: ThemeManager.surfaceColor
        border.color: ThemeManager.borderColor
        border.width: 1
        radius: Theme.radiusMedium
    }

    ListModel {
        id: swatchModel
        ListElement { swatch: "#FF3B30" }
        ListElement { swatch: "#FF9500" }
        ListElement { swatch: "#34C759" }
        ListElement { swatch: "#1F6FEB" }
        ListElement { swatch: "#111111" }
    }

    contentItem: ColumnLayout {
        spacing: Theme.dp(10)

        Text {
            Layout.fillWidth: true
            text: I18n.t("Vẽ hình", "Draw a picture")
            textFormat: Text.PlainText
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontBodyLarge
            font.weight: Font.DemiBold
            color: ThemeManager.textColor
        }

        Rectangle {
            id: drawArea
            objectName: "doodleDrawArea"
            Layout.alignment: Qt.AlignHCenter
            Layout.preferredWidth: Theme.dp(476)
            Layout.preferredHeight: Theme.dp(300)
            color: "#FFFFFF"
            border.color: ThemeManager.borderColor
            border.width: 1
            clip: true

            Canvas {
                id: doodleCanvas
                objectName: "doodleCanvas"
                anchors.fill: drawArea
                onPaint: {
                    var ctx = getContext("2d")
                    ctx.fillStyle = "#FFFFFF"
                    ctx.fillRect(0, 0, width, height)
                    ctx.lineWidth = 4
                    ctx.lineCap = "round"
                    ctx.lineJoin = "round"
                    for (var i = 0; i < doodlePopup.strokeCount; i++) {
                        var s = doodlePopup.strokes.at(i) as AnnotationStroke
                        ctx.strokeStyle = s.color
                        if (s.pointCount < 2) continue
                        ctx.beginPath()
                        ctx.moveTo(s.pointX(0), s.pointY(0))
                        for (var j = 1; j < s.pointCount; j++) ctx.lineTo(s.pointX(j), s.pointY(j))
                        ctx.stroke()
                    }
                }
            }

            MouseArea {
                id: drawMouse
                anchors.fill: drawArea
                cursorShape: Qt.CrossCursor
                onPressed: mouse => {
                    doodlePopup.currentStroke = doodlePopup.strokes.startStroke("pen", doodlePopup.penColor, mouse.x, mouse.y);
                    doodleCanvas.requestPaint();
                }
                onPositionChanged: mouse => {
                    if (!drawMouse.pressed || doodlePopup.currentStroke === null) return;
                    doodlePopup.currentStroke.addPoint(mouse.x, mouse.y);
                    doodleCanvas.requestPaint();
                }
                onReleased: doodlePopup.currentStroke = null
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.dp(8)

            Repeater {
                model: swatchModel
                delegate: Rectangle {
                    id: swatchTile
                    required property string swatch
                    width: Theme.dp(22)
                    height: Theme.dp(22)
                    radius: width / 2
                    color: swatchTile.swatch
                    border.width: doodlePopup.penColor === swatchTile.swatch ? Theme.dp(2) : 0
                    border.color: ThemeManager.textColor
                    MouseArea {
                        anchors.fill: swatchTile
                        cursorShape: Qt.PointingHandCursor
                        onClicked: doodlePopup.penColor = swatchTile.swatch
                    }
                }
            }

            Item { Layout.fillWidth: true }

            ZButton {
                variant: "secondary"
                text: I18n.t("Hoàn tác", "Undo")
                enabled: doodlePopup.strokeCount > 0
                onClicked: doodlePopup.undoStroke()
            }
            ZButton {
                variant: "secondary"
                text: I18n.t("Xóa hết", "Clear")
                enabled: doodlePopup.strokeCount > 0
                onClicked: doodlePopup.clearStrokes()
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.dp(8)

            Text {
                Layout.fillWidth: true
                visible: doodlePopup.failed
                text: I18n.t("Không lưu được hình vẽ. Hãy thử lại.", "Couldn't save the drawing. Try again.")
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSmall
                color: Theme.badgeRed
            }
            Item {
                Layout.fillWidth: true
                visible: !doodlePopup.failed
            }

            ZButton {
                variant: "secondary"
                text: I18n.t("Hủy", "Cancel")
                onClicked: doodlePopup.close()
            }
            ZButton {
                objectName: "doodleAddButton"
                enabled: doodlePopup.strokeCount > 0
                text: I18n.t("Thêm vào tin nhắn", "Add to message")
                onClicked: doodleCanvas.grabToImage(doodlePopup.finishDoodle)
            }
        }
    }
}

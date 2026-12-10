pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import Zalos

ZPopup {
    id: bgPopup
    objectName: "drawingBackgroundPopup"
    signal closedRequested()
    property string sourceUrl: ""
    readonly property bool hasPicture: bgPopup.sourceUrl.length > 0
    readonly property bool pictureReady: cropImage.status === Image.Ready && cropImage.paintedWidth > 0
    readonly property real paintX: cropImage.x + (cropImage.width - cropImage.paintedWidth) / 2
    readonly property real paintY: cropImage.y + (cropImage.height - cropImage.paintedHeight) / 2
    readonly property real paintW: cropImage.paintedWidth
    readonly property real paintH: cropImage.paintedHeight

    function chooseColor(hex: string): void {
        ImageViewerState.setComposingBackground(ZaloClient.blankDrawingUrl(hex));
        bgPopup.close();
    }
    function fitFrame(): void {
        if (!bgPopup.pictureReady) return;
        const w = Math.min(bgPopup.paintW, bgPopup.paintH * 1.5);
        cropFrame.width = w;
        cropFrame.height = w / 1.5;
        cropFrame.x = bgPopup.paintX + (bgPopup.paintW - w) / 2;
        cropFrame.y = bgPopup.paintY + (bgPopup.paintH - cropFrame.height) / 2;
    }
    function dragCorner(corner: string, px: real, py: real): void {
        if (!bgPopup.pictureReady) return;
        const right = cropFrame.x + cropFrame.width;
        const bottom = cropFrame.y + cropFrame.height;
        const maxRight = bgPopup.paintX + bgPopup.paintW;
        const maxBottom = bgPopup.paintY + bgPopup.paintH;
        const anchorLeft = corner === "br" || corner === "tr";
        const anchorTop = corner === "br" || corner === "bl";
        const anchorX = anchorLeft ? cropFrame.x : right;
        const anchorY = anchorTop ? cropFrame.y : bottom;
        const rawW = anchorLeft ? px - anchorX : anchorX - px;
        const maxWX = anchorLeft ? maxRight - anchorX : anchorX - bgPopup.paintX;
        const maxWY = (anchorTop ? maxBottom - anchorY : anchorY - bgPopup.paintY) * 1.5;
        const maxW = maxWX < maxWY ? maxWX : maxWY;
        let w = rawW < maxW ? rawW : maxW;
        w = w < 40 ? 40 : w;
        cropFrame.width = w;
        cropFrame.height = w / 1.5;
        cropFrame.x = anchorLeft ? anchorX : anchorX - w;
        cropFrame.y = anchorTop ? anchorY : anchorY - cropFrame.height;
    }
    function applyCrop(): void {
        if (!bgPopup.pictureReady) return;
        ZaloClient.cropDrawingBackground(bgPopup.sourceUrl,
            (cropFrame.x - bgPopup.paintX) / bgPopup.paintW,
            (cropFrame.y - bgPopup.paintY) / bgPopup.paintH,
            cropFrame.width / bgPopup.paintW,
            cropFrame.height / bgPopup.paintH);
        bgPopup.close();
    }

    onClosed: bgPopup.closedRequested()
    margins: Theme.dp(8)
    width: Theme.dp(480)
    padding: Theme.dp(12)
    modal: true
    focus: true
    closePolicy: T.Popup.CloseOnEscape | T.Popup.CloseOnPressOutside
    anchors.centerIn: T.Overlay.overlay

    background: Rectangle {
        color: ThemeManager.surfaceColor
        border.color: ThemeManager.borderColor
        border.width: 1
        radius: Theme.radiusMedium
    }

    ListModel {
        id: swatchModel
        ListElement { swatch: "#FFFFFF" }
        ListElement { swatch: "#F2F2F2" }
        ListElement { swatch: "#FFF4C2" }
        ListElement { swatch: "#D9EEFF" }
        ListElement { swatch: "#E4F5E1" }
        ListElement { swatch: "#2B2B2B" }
    }

    ZFilePicker {
        id: backgroundPicker
        title: I18n.t("Chọn ảnh làm nền", "Choose a background picture")
        fileMode: ZFilePicker.OpenFile
        nameFilters: [I18n.t("Hình ảnh (*.png *.jpg *.jpeg *.webp *.bmp)", "Images (*.png *.jpg *.jpeg *.webp *.bmp)"),
                      I18n.t("Tất cả tệp (*)", "All files (*)")]
        onAccepted: bgPopup.sourceUrl = selectedFile.toString()
    }

    contentItem: ColumnLayout {
        spacing: Theme.dp(10)

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.dp(8)

            Text {
                Layout.fillWidth: true
                text: I18n.t("Nền bản vẽ", "Drawing background")
                textFormat: Text.PlainText
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontBodyLarge
                font.weight: Font.DemiBold
                color: ThemeManager.textColor
            }

            ZIconButton {
                objectName: "drawingBackgroundClose"
                iconName: "close"
                iconSize: 16
                tooltip: I18n.t("Đóng (Esc)", "Close (Esc)")
                onClicked: bgPopup.close()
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
                    width: Theme.dp(26)
                    height: Theme.dp(26)
                    radius: width / 2
                    color: swatchTile.swatch
                    border.width: 1
                    border.color: ThemeManager.borderColor
                    MouseArea {
                        anchors.fill: swatchTile
                        cursorShape: Qt.PointingHandCursor
                        onClicked: bgPopup.chooseColor(swatchTile.swatch)
                    }
                }
            }
        }

        Rectangle {
            id: cropArea
            objectName: "drawingBackgroundCropArea"
            Layout.fillWidth: true
            Layout.preferredHeight: Theme.dp(300)
            color: "#111111"
            clip: true

            Image {
                id: cropImage
                anchors.fill: cropArea
                source: bgPopup.sourceUrl
                fillMode: Image.PreserveAspectFit
                asynchronous: true
                onStatusChanged: if (cropImage.status === Image.Ready) bgPopup.fitFrame()
            }

            Text {
                anchors.centerIn: cropArea
                visible: !bgPopup.hasPicture
                text: I18n.t("Chọn ảnh để cắt phần làm nền", "Pick a picture to crop the background from")
                textFormat: Text.PlainText
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontBody
                color: "#CFD3D8"
            }

            Rectangle {
                id: cropFrame
                objectName: "drawingBackgroundCropFrame"
                visible: bgPopup.pictureReady
                color: "#22FFFFFF"
                border.color: Theme.zaloBlue
                border.width: 2

                MouseArea {
                    anchors.fill: cropFrame
                    cursorShape: Qt.SizeAllCursor
                    drag.target: cropFrame
                    drag.axis: Drag.XAndYAxis
                    drag.minimumX: bgPopup.paintX
                    drag.maximumX: bgPopup.paintX + bgPopup.paintW - cropFrame.width
                    drag.minimumY: bgPopup.paintY
                    drag.maximumY: bgPopup.paintY + bgPopup.paintH - cropFrame.height
                }
            }

            component CornerHandle: Rectangle {
                id: corner
                required property string cornerName
                property real cx: 0
                property real cy: 0
                visible: bgPopup.pictureReady
                x: corner.cx - width / 2
                y: corner.cy - height / 2
                width: Theme.dp(16)
                height: Theme.dp(16)
                radius: width / 2
                color: "#FFFFFF"
                border.color: Theme.zaloBlue
                border.width: 2

                MouseArea {
                    anchors.fill: corner
                    cursorShape: Qt.SizeFDiagCursor
                    onPositionChanged: (mouse) => {
                        const p = corner.mapToItem(cropArea, mouse.x, mouse.y);
                        bgPopup.dragCorner(corner.cornerName, p.x, p.y);
                    }
                }
            }

            CornerHandle { cornerName: "tl"; cx: cropFrame.x; cy: cropFrame.y }
            CornerHandle { cornerName: "tr"; cx: cropFrame.x + cropFrame.width; cy: cropFrame.y }
            CornerHandle { cornerName: "bl"; cx: cropFrame.x; cy: cropFrame.y + cropFrame.height }
            CornerHandle { cornerName: "br"; cx: cropFrame.x + cropFrame.width; cy: cropFrame.y + cropFrame.height }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.dp(8)

            ZButton {
                variant: "secondary"
                text: I18n.t("Chọn ảnh từ máy", "Pick a picture")
                onClicked: backgroundPicker.open()
            }

            Item { Layout.fillWidth: true }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.dp(8)

            Item { Layout.fillWidth: true }

            ZButton {
                variant: "secondary"
                text: I18n.t("Hủy", "Cancel")
                onClicked: bgPopup.close()
            }
            ZButton {
                objectName: "drawingBackgroundApply"
                enabled: bgPopup.pictureReady
                text: I18n.t("Dùng vùng này làm nền", "Use this area as background")
                onClicked: bgPopup.applyCrop()
            }
        }
    }
}

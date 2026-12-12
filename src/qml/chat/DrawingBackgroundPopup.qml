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
    property int mode: bgPopup.sourceUrl.length > 0 ? 1 : 0
    property string pickedColor: "#FFFFFF"
    readonly property bool hasPicture: bgPopup.sourceUrl.length > 0
    readonly property bool pictureReady: cropImage.status === Image.Ready && cropImage.paintedWidth > 0
    readonly property real paintX: cropImage.x + (cropImage.width - cropImage.paintedWidth) / 2
    readonly property real paintY: cropImage.y + (cropImage.height - cropImage.paintedHeight) / 2
    readonly property real paintW: cropImage.paintedWidth
    readonly property real paintH: cropImage.paintedHeight

    function pickedName(): string {
        for (let i = 0; i < swatchModel.count; ++i) {
            const entry = swatchModel.get(i);
            if (entry.swatch === bgPopup.pickedColor) return I18n.t(entry.nameVi, entry.nameEn);
        }
        return "";
    }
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
        ListElement { swatch: "#FFFFFF"; nameVi: "Trắng"; nameEn: "White" }
        ListElement { swatch: "#F2F2F2"; nameVi: "Xám nhạt"; nameEn: "Light grey" }
        ListElement { swatch: "#FFF4C2"; nameVi: "Vàng kem"; nameEn: "Cream" }
        ListElement { swatch: "#D9EEFF"; nameVi: "Xanh nhạt"; nameEn: "Light blue" }
        ListElement { swatch: "#E4F5E1"; nameVi: "Xanh lá nhạt"; nameEn: "Light green" }
        ListElement { swatch: "#2B2B2B"; nameVi: "Đen xám"; nameEn: "Dark grey" }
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
        spacing: Theme.dp(12)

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

            ZButton {
                objectName: "drawingBackgroundModeColor"
                Layout.fillWidth: true
                variant: bgPopup.mode === 0 ? "tonal" : "secondary"
                text: I18n.t("Màu nền", "Solid color")
                onClicked: bgPopup.mode = 0
            }
            ZButton {
                objectName: "drawingBackgroundModePicture"
                Layout.fillWidth: true
                variant: bgPopup.mode === 1 ? "tonal" : "secondary"
                text: I18n.t("Ảnh từ máy", "Picture from this computer")
                onClicked: bgPopup.mode = 1
            }
        }

        ColumnLayout {
            visible: bgPopup.mode === 0
            Layout.fillWidth: true
            spacing: Theme.dp(10)

            Text {
                Layout.fillWidth: true
                text: I18n.t("Chọn một màu, sau đó bấm \"Dùng màu này\"", "Pick a colour, then press \"Use this colour\"")
                textFormat: Text.PlainText
                wrapMode: Text.WordWrap
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontBody
                color: ThemeManager.secondaryTextColor
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: Theme.dp(10)

                Repeater {
                    model: swatchModel
                    delegate: Rectangle {
                        id: swatchTile
                        required property string swatch
                        required property string nameVi
                        required property string nameEn
                        readonly property bool selected: bgPopup.pickedColor === swatchTile.swatch
                        Layout.preferredWidth: Theme.dp(38)
                        Layout.preferredHeight: Theme.dp(38)
                        radius: width / 2
                        color: swatchTile.swatch
                        border.width: swatchTile.selected ? 3 : 1
                        border.color: swatchTile.selected ? Theme.zaloBlue : ThemeManager.borderColor
                        Accessible.name: I18n.t(swatchTile.nameVi, swatchTile.nameEn)
                        MouseArea {
                            anchors.fill: swatchTile
                            cursorShape: Qt.PointingHandCursor
                            onClicked: bgPopup.pickedColor = swatchTile.swatch
                        }
                    }
                }

                Item { Layout.fillWidth: true }
            }

            Text {
                Layout.fillWidth: true
                text: I18n.t("Màu đang chọn: ", "Selected: ") + bgPopup.pickedName()
                textFormat: Text.PlainText
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontCaption
                color: ThemeManager.secondaryTextColor
            }

            Rectangle {
                objectName: "drawingBackgroundColorPreview"
                Layout.fillWidth: true
                Layout.preferredHeight: Theme.dp(120)
                radius: Theme.radiusMedium
                color: bgPopup.pickedColor
                border.width: 1
                border.color: ThemeManager.borderColor
                Text {
                    anchors.centerIn: parent
                    text: I18n.t("Xem trước", "Preview")
                    textFormat: Text.PlainText
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontCaption
                    color: bgPopup.pickedColor === "#2B2B2B" ? "#FFFFFF" : "#2A2621"
                }
            }

            RowLayout {
                Layout.fillWidth: true
                Item { Layout.fillWidth: true }
                ZButton {
                    objectName: "drawingBackgroundUseColor"
                    text: I18n.t("Dùng màu này", "Use this colour")
                    onClicked: bgPopup.chooseColor(bgPopup.pickedColor)
                }
            }
        }

        ColumnLayout {
            visible: bgPopup.mode === 1 && !bgPopup.hasPicture
            Layout.fillWidth: true
            Layout.preferredHeight: Theme.dp(300)
            spacing: Theme.dp(12)

            Item { Layout.fillHeight: true }

            Text {
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignHCenter
                text: I18n.t("Chưa chọn ảnh nào", "No picture chosen yet")
                textFormat: Text.PlainText
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontBody
                color: ThemeManager.secondaryTextColor
            }
            Text {
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
                text: I18n.t("Chọn ảnh từ máy, rồi kéo khung để lấy phần làm nền (tỉ lệ 3:2)",
                             "Pick a picture from your computer, then drag the frame over the part to use (3:2)")
                textFormat: Text.PlainText
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontCaption
                color: ThemeManager.secondaryTextColor
            }
            ZButton {
                Layout.alignment: Qt.AlignHCenter
                objectName: "drawingBackgroundPickFirst"
                text: I18n.t("Chọn ảnh từ máy", "Pick a picture")
                onClicked: backgroundPicker.open()
            }

            Item { Layout.fillHeight: true }
        }

        ColumnLayout {
            visible: bgPopup.mode === 1 && bgPopup.hasPicture
            Layout.fillWidth: true
            spacing: Theme.dp(10)

            Text {
                Layout.fillWidth: true
                text: I18n.t("Kéo khung (tỉ lệ 3:2) để chọn phần làm nền", "Drag the frame (3:2) over the part to use as background")
                textFormat: Text.PlainText
                wrapMode: Text.WordWrap
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontBody
                color: ThemeManager.secondaryTextColor
            }

            Rectangle {
                id: cropArea
                objectName: "drawingBackgroundCropArea"
                Layout.fillWidth: true
                Layout.preferredHeight: Theme.dp(300)
                color: ThemeManager.backgroundColor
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
                    color: ThemeManager.secondaryTextColor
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
                    text: I18n.t("Chọn ảnh khác", "Pick another picture")
                    onClicked: backgroundPicker.open()
                }
                Item { Layout.fillWidth: true }
                ZButton {
                    objectName: "drawingBackgroundApply"
                    enabled: bgPopup.pictureReady
                    text: I18n.t("Dùng vùng này làm nền", "Use this area as background")
                    onClicked: bgPopup.applyCrop()
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.topMargin: Theme.dp(4)
            Item { Layout.fillWidth: true }
            ZButton {
                variant: "secondary"
                text: I18n.t("Đóng", "Close")
                onClicked: bgPopup.close()
            }
        }
    }
}

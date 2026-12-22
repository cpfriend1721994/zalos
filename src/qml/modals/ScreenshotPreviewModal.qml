pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Shapes
import Zalos

Item {
    id: root
    objectName: "screenshotPreviewModal"
    anchors.fill: parent
    z: 240
    visible: ZaloClient.screenshot.previewOpen

    property string mode: "none"
    property bool dragging: false
    property real dragStartX: 0
    property real dragStartY: 0
    property real dragEndX: 0
    property real dragEndY: 0
    property bool annotating: false
    property bool textEditing: false
    property real textAnchorX: 0
    property real textAnchorY: 0

    readonly property bool regionMode: root.mode === "mosaic" || root.mode === "crop"
    readonly property bool annotationMode: root.mode === "arrow" || root.mode === "rect"
        || root.mode === "pen" || root.mode === "text"

    readonly property bool canSendOrDraft: ZaloClient.isLoggedIn
        && (ZaloClient.currentConversationId !== ""
            || ZaloClient.myCloudId !== ""
            || ZaloClient.conversationModel.rowCount() > 0)
    readonly property real paintedX: (previewImage.width - previewImage.paintedWidth) * 0.5
    readonly property real paintedY: (previewImage.height - previewImage.paintedHeight) * 0.5
    readonly property real selX: Math.min(root.dragStartX, root.dragEndX)
    readonly property real selY: Math.min(root.dragStartY, root.dragEndY)
    readonly property real selW: Math.abs(root.dragEndX - root.dragStartX)
    readonly property real selH: Math.abs(root.dragEndY - root.dragStartY)
    readonly property int selPixelW: previewImage.paintedWidth > 4
        ? Math.max(1, Math.round(root.selW / previewImage.paintedWidth * ZaloClient.screenshot.imageWidth)) : 0
    readonly property int selPixelH: previewImage.paintedHeight > 4
        ? Math.max(1, Math.round(root.selH / previewImage.paintedHeight * ZaloClient.screenshot.imageHeight)) : 0

    function resetDrag(): void {
        root.dragging = false;
        root.dragStartX = 0;
        root.dragStartY = 0;
        root.dragEndX = 0;
        root.dragEndY = 0;
    }

    function clampX(x: real): real {
        const minX = root.paintedX;
        const maxX = root.paintedX + previewImage.paintedWidth;
        return Math.max(minX, Math.min(maxX, x));
    }

    function clampY(y: real): real {
        const minY = root.paintedY;
        const maxY = root.paintedY + previewImage.paintedHeight;
        return Math.max(minY, Math.min(maxY, y));
    }

    function normX(x: real): real {
        return (x - root.paintedX) / previewImage.paintedWidth;
    }

    function normY(y: real): real {
        return (y - root.paintedY) / previewImage.paintedHeight;
    }

    function toggleMode(name: string): void {
        root.finishText(true);
        root.mode = root.mode === name ? "none" : name;
    }

    function pressAnnotation(x: real, y: real): void {
        root.finishText(true);
        if (root.mode === "text") {
            root.beginText(x, y);
            return;
        }
        root.annotating = true;
        ZaloClient.screenshot.annotations.beginShape(root.mode, root.normX(x), root.normY(y));
    }

    function releaseAnnotation(): void {
        if (!root.annotating) return;
        root.annotating = false;
        ZaloClient.screenshot.annotations.endShape("");
    }

    function beginText(x: real, y: real): void {
        root.textAnchorX = x;
        root.textAnchorY = y;
        root.textEditing = true;
        annotationText.text = "";
        ZaloClient.screenshot.annotations.beginShape("text", root.normX(x), root.normY(y));
        annotationText.forceActiveFocus();
    }

    function finishText(commit: bool): void {
        if (!root.textEditing) return;
        root.textEditing = false;
        const typed = annotationText.text;
        annotationText.text = "";
        ZaloClient.screenshot.annotations.endShape(commit ? typed : "");
        card.forceActiveFocus();
    }

    function hintText(current: string): string {
        if (current === "mosaic") {
            return I18n.t("Kéo chuột trên ảnh để che mờ thông tin nhạy cảm", "Drag across the image to blur sensitive details");
        }
        if (current === "arrow") {
            return I18n.t("Kéo chuột trên ảnh để vẽ mũi tên", "Drag across the image to draw an arrow");
        }
        if (current === "rect") {
            return I18n.t("Kéo chuột trên ảnh để vẽ khung", "Drag across the image to draw a rectangle");
        }
        if (current === "pen") {
            return I18n.t("Kéo chuột trên ảnh để vẽ bằng bút", "Drag across the image to draw freehand");
        }
        if (current === "text") {
            return I18n.t("Bấm vào ảnh để nhập chữ, Enter để xong", "Click the image to type, Enter to finish");
        }
        if (ZaloClient.screenshot.captureMode === "window_region" && !ZaloClient.screenshot.hasCrop) {
            return I18n.t("Kéo chuột trên ảnh để chọn vùng cửa sổ Zalos cần chụp", "Drag across the image to select a region of the Zalos window");
        }
        return I18n.t("Kéo chuột trên ảnh để cắt vùng mong muốn", "Drag across the image to crop the selected region");
    }

    function syncInitialState(): void {
        ZaloClient.screenshot.darkBackdrop = ThemeManager.isDarkMode;
        root.mode = ZaloClient.screenshot.captureMode === "window_region" ? "crop" : "none";
        root.annotating = false;
        root.textEditing = false;
        annotationText.text = "";
        root.resetDrag();
        card.forceActiveFocus();
    }

    function openSaveDialog(): void {
        savePicker.currentFile = ZaloClient.timestampedDownloadFileUrl("zalos-screenshot.png");
        savePicker.open();
    }

    Component.onCompleted: {
        if (root.visible) root.syncInitialState();
    }

    onVisibleChanged: {
        if (root.visible) {
            root.syncInitialState();
        } else {
            root.mode = "none";
            root.annotating = false;
            root.textEditing = false;
            root.resetDrag();
        }
    }

    Connections {
        target: ThemeManager
        function onDarkModeChanged(): void {
            ZaloClient.screenshot.darkBackdrop = ThemeManager.isDarkMode;
        }
    }

    ZModalScrim {
        onDismissed: ZaloClient.screenshot.closePreview()
    }

    Shortcut {
        enabled: root.visible && !root.textEditing
        sequences: ["Escape"]
        onActivated: ZaloClient.screenshot.closePreview()
    }

    Shortcut {
        enabled: root.visible
        sequences: ZaloClient.shortcuts.keySequences("edit.copy")
        onActivated: ZaloClient.screenshot.copyToClipboard()
    }

    Shortcut {
        enabled: root.visible
        sequences: ["Ctrl+S"]
        onActivated: root.openSaveDialog()
    }

    Shortcut {
        enabled: root.visible && ZaloClient.screenshot.canUndo && !root.textEditing
        sequences: ["Ctrl+Z"]
        onActivated: ZaloClient.screenshot.undoEdit()
    }

    ZFilePicker {
        id: savePicker
        title: I18n.t("Lưu ảnh chụp màn hình", "Save screenshot")
        fileMode: ZFilePicker.SaveFile
        nameFilters: [
            I18n.t("Ảnh PNG (*.png)", "PNG image (*.png)"),
            I18n.t("Ảnh JPEG (*.jpg *.jpeg)", "JPEG image (*.jpg *.jpeg)"),
            I18n.t("Tất cả tệp (*)", "All files (*)")
        ]
        onAccepted: ZaloClient.screenshot.saveToUrl(savePicker.selectedFile)
    }

    ZModalCard {
        id: card
        objectName: "screenshotPreviewCard"
        width: Math.min(root.width - Theme.dp(32), Theme.dp(880))
        height: Math.min(root.height - Theme.dp(32), Theme.dp(700))
        showHeader: false
        contentMargins: Theme.dp(16)
        contentSpacing: Theme.dp(10)
        focus: true

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.dp(10)

            ZText {
                text: I18n.t("Xem trước ảnh chụp", "Screenshot preview")
                font.pixelSize: Theme.fontTitle
                font.weight: Font.DemiBold
            }

            Rectangle {
                visible: ZaloClient.screenshot.imageWidth > 0 && ZaloClient.screenshot.imageHeight > 0
                radius: Theme.dp(10)
                color: ThemeManager.cardBackgroundColor
                border.color: ThemeManager.borderColor
                border.width: 1
                implicitWidth: sizePillText.implicitWidth + Theme.dp(16)
                implicitHeight: Theme.dp(24)

                ZText {
                    id: sizePillText
                    anchors.centerIn: parent
                    text: ZaloClient.screenshot.imageWidth + " × " + ZaloClient.screenshot.imageHeight
                          + (ZaloClient.screenshot.aspectRatioLabel !== "" ? " · " + ZaloClient.screenshot.aspectRatioLabel : "")
                    font.pixelSize: Theme.fontCaption
                    color: ThemeManager.secondaryTextColor
                }
            }

            Item { Layout.fillWidth: true }

            ZIconButton {
                objectName: "screenshotPreviewCloseButton"
                iconName: "close"
                tooltip: I18n.t("Đóng (Esc)", "Close (Esc)")
                onClicked: ZaloClient.screenshot.closePreview()
            }
        }

        Rectangle {
            id: modeHintBanner
            objectName: "screenshotModeHint"
            visible: root.mode !== "none"
            Layout.fillWidth: true
            implicitHeight: modeHintText.implicitHeight + Theme.dp(12)
            radius: Theme.radiusSmall
            color: Theme.zaloBlueLight

            ZText {
                id: modeHintText
                anchors.left: modeHintBanner.left
                anchors.right: modeHintBanner.right
                anchors.verticalCenter: modeHintBanner.verticalCenter
                anchors.leftMargin: Theme.dp(12)
                anchors.rightMargin: Theme.dp(12)
                wrapMode: Text.WordWrap
                text: root.hintText(root.mode)
                font.pixelSize: Theme.fontSmall
                font.weight: Font.Medium
                color: Theme.zaloBlueTonalText
            }
        }

        Rectangle {
            id: stage
            Layout.fillWidth: true
            Layout.fillHeight: true
            radius: Theme.radiusMedium
            color: ThemeManager.cardBackgroundColor
            border.color: ThemeManager.borderColor
            border.width: 1
            clip: true

            ZBusyIndicator {
                anchors.centerIn: parent
                visible: previewImage.status === Image.Loading
                running: visible && root.visible
            }

            Image {
                id: previewImage
                objectName: "screenshotPreviewImage"
                anchors.fill: parent
                anchors.margins: Theme.dp(12)
                source: ZaloClient.screenshot.previewUrl
                fillMode: Image.PreserveAspectFit
                asynchronous: true
                sourceSize.width: 2048
                sourceSize.height: 2048
                smooth: true
                mipmap: true
                cache: false
            }

            Item {
                id: annotationLayer
                objectName: "screenshotAnnotationLayer"
                x: previewImage.x + root.paintedX
                y: previewImage.y + root.paintedY
                width: ZaloClient.screenshot.imageWidth
                height: ZaloClient.screenshot.imageHeight
                transformOrigin: Item.TopLeft
                scale: previewImage.paintedWidth > 4 && ZaloClient.screenshot.imageWidth > 0
                    ? previewImage.paintedWidth / ZaloClient.screenshot.imageWidth : 1
                clip: true

                Shape {
                    anchors.fill: parent

                    Repeater {
                        model: ZaloClient.screenshot.annotations

                        delegate: ShapePath {
                            id: strokePath
                            required property color shapeColor
                            required property var shapePoints

                            strokeColor: strokePath.shapeColor
                            strokeWidth: ZaloClient.screenshot.annotations.strokeWidth
                            fillColor: "transparent"
                            capStyle: ShapePath.RoundCap
                            joinStyle: ShapePath.RoundJoin

                            PathPolyline { path: strokePath.shapePoints }
                        }
                    }
                }

                Repeater {
                    model: ZaloClient.screenshot.annotations

                    delegate: ZText {
                        required property color shapeColor
                        required property string shapeText
                        required property point shapeAnchor

                        x: shapeAnchor.x
                        y: shapeAnchor.y
                        text: shapeText
                        color: shapeColor
                        font.weight: Font.DemiBold
                        font.pixelSize: ZaloClient.screenshot.annotations.fontPixelSize
                    }
                }
            }

            Item {
                id: cropScrim
                visible: root.dragging && root.selW > 2 && root.selH > 2 && root.mode === "crop"
                x: previewImage.x + root.paintedX
                y: previewImage.y + root.paintedY
                width: previewImage.paintedWidth
                height: previewImage.paintedHeight
                clip: true

                readonly property real localX: root.selX - root.paintedX
                readonly property real localY: root.selY - root.paintedY

                Rectangle { x: 0; y: 0; width: cropScrim.width; height: Math.max(0, cropScrim.localY); color: "#73000000" }
                Rectangle { x: 0; y: cropScrim.localY + root.selH; width: cropScrim.width; height: Math.max(0, cropScrim.height - cropScrim.localY - root.selH); color: "#73000000" }
                Rectangle { x: 0; y: cropScrim.localY; width: Math.max(0, cropScrim.localX); height: root.selH; color: "#73000000" }
                Rectangle { x: cropScrim.localX + root.selW; y: cropScrim.localY; width: Math.max(0, cropScrim.width - cropScrim.localX - root.selW); height: root.selH; color: "#73000000" }
            }

            Rectangle {
                id: selectionBox
                visible: root.dragging && root.selW > 2 && root.selH > 2
                x: previewImage.x + root.selX
                y: previewImage.y + root.selY
                width: root.selW
                height: root.selH
                color: root.mode === "crop" ? "transparent" : ThemeManager.warningTintColor
                border.color: root.mode === "crop" ? Theme.zaloBlue : Theme.warningColor
                border.width: 2
                radius: Theme.dp(2)
            }

            Rectangle {
                visible: root.dragging && root.selW > 12 && root.selH > 12
                x: Math.min(stage.width - width - Theme.dp(8), Math.max(Theme.dp(8), selectionBox.x))
                y: selectionBox.y > Theme.dp(32) ? selectionBox.y - height - Theme.dp(4) : selectionBox.y + Theme.dp(4)
                implicitWidth: dragDimText.implicitWidth + Theme.dp(12)
                implicitHeight: Theme.dp(22)
                radius: Theme.dp(4)
                color: "#CC0F172A"

                ZText {
                    id: dragDimText
                    anchors.centerIn: parent
                    text: root.selPixelW + " × " + root.selPixelH
                    font.pixelSize: Theme.fontCaption
                    font.weight: Font.DemiBold
                    color: Theme.textOnColor
                }
            }

            MouseArea {
                id: dragArea
                anchors.fill: previewImage
                enabled: root.regionMode && previewImage.paintedWidth > 4 && previewImage.paintedHeight > 4
                cursorShape: root.regionMode ? Qt.CrossCursor : Qt.ArrowCursor

                onPressed: function(mouse: MouseEvent): void {
                    const cx = root.clampX(mouse.x);
                    const cy = root.clampY(mouse.y);
                    root.dragging = true;
                    root.dragStartX = cx;
                    root.dragStartY = cy;
                    root.dragEndX = cx;
                    root.dragEndY = cy;
                }

                onPositionChanged: function(mouse: MouseEvent): void {
                    if (!root.dragging) return;
                    root.dragEndX = root.clampX(mouse.x);
                    root.dragEndY = root.clampY(mouse.y);
                }

                onReleased: {
                    if (!root.dragging) return;
                    const pw = previewImage.paintedWidth;
                    const ph = previewImage.paintedHeight;
                    if (pw > 4 && ph > 4 && root.selW > 6 && root.selH > 6) {
                        const nx = (root.selX - root.paintedX) / pw;
                        const ny = (root.selY - root.paintedY) / ph;
                        const nw = root.selW / pw;
                        const nh = root.selH / ph;
                        if (root.mode === "mosaic") {
                            ZaloClient.screenshot.addMosaicRect(nx, ny, nw, nh);
                        } else if (root.mode === "crop") {
                            ZaloClient.screenshot.applyCrop(nx, ny, nw, nh);
                            root.mode = "none";
                        }
                    }
                    root.resetDrag();
                }

                onCanceled: root.resetDrag()
            }

            MouseArea {
                id: annotationArea
                objectName: "screenshotAnnotationArea"
                anchors.fill: previewImage
                enabled: root.annotationMode && previewImage.paintedWidth > 4 && previewImage.paintedHeight > 4
                cursorShape: root.mode === "text" ? Qt.IBeamCursor : Qt.CrossCursor

                onPressed: function(mouse: MouseEvent): void {
                    root.pressAnnotation(mouse.x, mouse.y);
                }

                onPositionChanged: function(mouse: MouseEvent): void {
                    if (!root.annotating) return;
                    ZaloClient.screenshot.annotations.extendShape(root.normX(mouse.x), root.normY(mouse.y));
                }

                onReleased: root.releaseAnnotation()
                onCanceled: root.releaseAnnotation()
            }

            ZTextField {
                id: annotationText
                objectName: "screenshotAnnotationText"
                visible: root.textEditing
                x: Math.min(stage.width - width - Theme.dp(8), Math.max(Theme.dp(8), previewImage.x + root.textAnchorX))
                y: previewImage.y + root.textAnchorY
                width: Theme.dp(220)
                maximumLength: 200
                placeholderText: I18n.t("Nhập chữ", "Type text")
                onAccepted: root.finishText(true)
                onEditingFinished: root.finishText(true)
                Keys.onEscapePressed: root.finishText(false)
            }
        }

        Rectangle {
            id: editToolbarBox
            Layout.fillWidth: true
            implicitHeight: editFlow.implicitHeight + Theme.dp(16)
            radius: Theme.radiusMedium
            color: ThemeManager.cardBackgroundColor
            border.color: ThemeManager.borderColor
            border.width: 1

            Flow {
                id: editFlow
                anchors.left: editToolbarBox.left
                anchors.right: editToolbarBox.right
                anchors.verticalCenter: editToolbarBox.verticalCenter
                anchors.margins: Theme.dp(8)
                spacing: Theme.dp(8)

                ZButton {
                    objectName: "screenshotMosaicButton"
                    variant: root.mode === "mosaic" ? "tonal" : "secondary"
                    active: root.mode === "mosaic"
                    iconName: "eye_off"
                    text: I18n.t("Che mờ", "Blur")
                    onClicked: root.toggleMode("mosaic")
                }

                ZButton {
                    objectName: "screenshotCropButton"
                    variant: root.mode === "crop" ? "tonal" : "secondary"
                    active: root.mode === "crop"
                    iconName: "crop"
                    text: I18n.t("Cắt ảnh", "Crop")
                    onClicked: root.toggleMode("crop")
                }

                ZButton {
                    objectName: "screenshotFrameButton"
                    variant: ZaloClient.screenshot.styledFrame ? "tonal" : "secondary"
                    active: ZaloClient.screenshot.styledFrame
                    iconName: "palette"
                    text: I18n.t("Khung đẹp", "Styled frame")
                    onClicked: ZaloClient.screenshot.styledFrame = !ZaloClient.screenshot.styledFrame
                }

                ZButton {
                    objectName: "screenshotArrowButton"
                    variant: root.mode === "arrow" ? "tonal" : "secondary"
                    active: root.mode === "arrow"
                    iconName: "call_made"
                    text: I18n.t("Mũi tên", "Arrow")
                    onClicked: root.toggleMode("arrow")
                }

                ZButton {
                    objectName: "screenshotRectButton"
                    variant: root.mode === "rect" ? "tonal" : "secondary"
                    active: root.mode === "rect"
                    text: I18n.t("Khung", "Rectangle")
                    onClicked: root.toggleMode("rect")
                }

                ZButton {
                    objectName: "screenshotTextButton"
                    variant: root.mode === "text" ? "tonal" : "secondary"
                    active: root.mode === "text"
                    iconName: "format_text"
                    text: I18n.t("Chữ", "Text")
                    onClicked: root.toggleMode("text")
                }

                ZButton {
                    objectName: "screenshotPenButton"
                    variant: root.mode === "pen" ? "tonal" : "secondary"
                    active: root.mode === "pen"
                    iconName: "edit"
                    text: I18n.t("Bút", "Pen")
                    onClicked: root.toggleMode("pen")
                }

                ZButton {
                    objectName: "screenshotUndoButton"
                    variant: "secondary"
                    iconName: "undo"
                    text: I18n.t("Hoàn tác", "Undo")
                    enabled: ZaloClient.screenshot.canUndo
                    onClicked: ZaloClient.screenshot.undoEdit()
                }

                ZButton {
                    objectName: "screenshotResetButton"
                    variant: "secondary"
                    iconName: "refresh"
                    text: I18n.t("Đặt lại", "Reset")
                    enabled: ZaloClient.screenshot.canReset
                    onClicked: {
                        root.finishText(false);
                        root.mode = "none";
                        ZaloClient.screenshot.resetEdits();
                    }
                }
            }
        }

        Flow {
            id: footerBar
            Layout.fillWidth: true
            spacing: Theme.dp(8)

            Row {
                id: exportButtonsRow
                spacing: Theme.dp(8)

                ZButton {
                    objectName: "screenshotCopyButton"
                    variant: "secondary"
                    iconName: "copy"
                    text: I18n.t("Sao chép", "Copy")
                    onClicked: ZaloClient.screenshot.copyToClipboard()
                }

                ZButton {
                    objectName: "screenshotSaveButton"
                    variant: "secondary"
                    iconName: "download"
                    text: I18n.t("Lưu ảnh…", "Save…")
                    onClicked: root.openSaveDialog()
                }
            }

            Item {
                width: Math.max(0, footerBar.width - exportButtonsRow.width - sendButtonsRow.width - Theme.dp(16))
                height: exportButtonsRow.height
                visible: width > 0
            }

            Row {
                id: sendButtonsRow
                spacing: Theme.dp(8)

                ZButton {
                    objectName: "screenshotDraftButton"
                    variant: "tonal"
                    iconName: "clip"
                    text: I18n.t("Đưa vào ô soạn thảo", "Add to composer")
                    enabled: root.canSendOrDraft
                    onClicked: ZaloClient.screenshot.addToDraft()
                }

                ZButton {
                    objectName: "screenshotSendButton"
                    variant: "primary"
                    iconName: "send"
                    text: I18n.t("Gửi ngay", "Send now")
                    enabled: root.canSendOrDraft
                    onClicked: ZaloClient.screenshot.sendToChat()
                }
            }
        }
    }
}

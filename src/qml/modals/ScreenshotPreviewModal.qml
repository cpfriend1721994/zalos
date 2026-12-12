pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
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

    readonly property bool canSendOrDraft: ZaloClient.isLoggedIn
        && (ZaloClient.currentConversationId.length > 0
            || ZaloClient.myCloudId.length > 0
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

    function syncInitialState(): void {
        ZaloClient.screenshot.darkBackdrop = ThemeManager.isDarkMode;
        root.mode = ZaloClient.screenshot.captureMode === "window_region" ? "crop" : "none";
        root.resetDrag();
        card.forceActiveFocus();
    }

    function openSaveDialog(): void {
        savePicker.currentFile = ZaloClient.downloadFileUrl("zalos-screenshot.png");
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
        enabled: root.visible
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
        enabled: root.visible && ZaloClient.screenshot.canUndo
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

    Rectangle {
        id: card
        objectName: "screenshotPreviewCard"
        anchors.centerIn: parent
        width: Math.min(root.width - Theme.dp(32), Theme.dp(880))
        height: Math.min(root.height - Theme.dp(32), Theme.dp(700))
        radius: Theme.dp(12)
        color: ThemeManager.surfaceColor
        border.color: ThemeManager.borderColor
        border.width: 1
        focus: true

        MouseArea { anchors.fill: parent }

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: Theme.dp(16)
            spacing: Theme.dp(10)

            RowLayout {
                Layout.fillWidth: true
                spacing: Theme.dp(10)

                Text {
                    textFormat: Text.PlainText
                    text: I18n.t("Xem trước ảnh chụp", "Screenshot preview")
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontTitle
                    font.weight: Font.DemiBold
                    color: ThemeManager.textColor
                }

                Rectangle {
                    visible: ZaloClient.screenshot.imageWidth > 0 && ZaloClient.screenshot.imageHeight > 0
                    radius: Theme.dp(10)
                    color: ThemeManager.cardBackgroundColor
                    border.color: ThemeManager.borderColor
                    border.width: 1
                    implicitWidth: sizePillText.implicitWidth + Theme.dp(16)
                    implicitHeight: Theme.dp(24)

                    Text {
                        id: sizePillText
                        anchors.centerIn: parent
                        textFormat: Text.PlainText
                        text: ZaloClient.screenshot.imageWidth + " × " + ZaloClient.screenshot.imageHeight
                              + (ZaloClient.screenshot.aspectRatioLabel.length > 0 ? " · " + ZaloClient.screenshot.aspectRatioLabel : "")
                        font.family: Theme.fontFamily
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

                Text {
                    id: modeHintText
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    anchors.leftMargin: Theme.dp(12)
                    anchors.rightMargin: Theme.dp(12)
                    textFormat: Text.PlainText
                    wrapMode: Text.WordWrap
                    text: root.mode === "mosaic"
                          ? I18n.t("Kéo chuột trên ảnh để che mờ thông tin nhạy cảm", "Drag across the image to blur sensitive details")
                          : (ZaloClient.screenshot.captureMode === "window_region" && !ZaloClient.screenshot.hasCrop
                             ? I18n.t("Kéo chuột trên ảnh để chọn vùng cửa sổ Zalos cần chụp", "Drag across the image to select a region of the Zalos window")
                             : I18n.t("Kéo chuột trên ảnh để cắt vùng mong muốn", "Drag across the image to crop the selected region"))
                    font.family: Theme.fontFamily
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
                    color: root.mode === "crop" ? "transparent" : Qt.alpha(Theme.warningColor, 0.2)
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

                    Text {
                        id: dragDimText
                        anchors.centerIn: parent
                        textFormat: Text.PlainText
                        text: root.selPixelW + " × " + root.selPixelH
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontCaption
                        font.weight: Font.DemiBold
                        color: Theme.textOnColor
                    }
                }

                MouseArea {
                    id: dragArea
                    anchors.fill: previewImage
                    enabled: root.mode !== "none" && previewImage.paintedWidth > 4 && previewImage.paintedHeight > 4
                    cursorShape: root.mode !== "none" ? Qt.CrossCursor : Qt.ArrowCursor

                    onPressed: function(mouse) {
                        const cx = root.clampX(mouse.x);
                        const cy = root.clampY(mouse.y);
                        root.dragging = true;
                        root.dragStartX = cx;
                        root.dragStartY = cy;
                        root.dragEndX = cx;
                        root.dragEndY = cy;
                    }

                    onPositionChanged: function(mouse) {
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
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    anchors.margins: Theme.dp(8)
                    spacing: Theme.dp(8)

                    ZButton {
                        objectName: "screenshotMosaicButton"
                        variant: root.mode === "mosaic" ? "tonal" : "secondary"
                        active: root.mode === "mosaic"
                        iconName: "eye_off"
                        text: I18n.t("Che mờ", "Blur")
                        onClicked: root.mode = root.mode === "mosaic" ? "none" : "mosaic"
                    }

                    ZButton {
                        objectName: "screenshotCropButton"
                        variant: root.mode === "crop" ? "tonal" : "secondary"
                        active: root.mode === "crop"
                        iconName: "crop"
                        text: I18n.t("Cắt ảnh", "Crop")
                        onClicked: root.mode = root.mode === "crop" ? "none" : "crop"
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
}

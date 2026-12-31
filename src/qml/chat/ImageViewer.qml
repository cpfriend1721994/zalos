pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Rectangle {
    id: root
    objectName: "imageViewerRoot"
    color: "#EB000000"
    focus: true

    property alias count: viewer.count
    property alias isVideo: viewer.isVideo
    property alias zoom: viewer.zoom
    property alias annotating: viewer.annotating
    readonly property bool screenshotMode: viewer.screenshotMode
    readonly property string currentUrl: ImageViewerState.currentUrl
    readonly property bool fullResDecode: ImageViewerState.fullResDecode
    readonly property int decodeSide: Math.max(512, Math.ceil(Math.max(stage.width, stage.height) * Screen.devicePixelRatio))
    readonly property int strokeCount: annotationCanvas.strokeCount
    readonly property alias currentDrawTool: annotationCanvas.tool
    readonly property bool canSendOrDraft: ZaloClient.isLoggedIn
        && (ZaloClient.currentConversationId !== ""
            || ZaloClient.myCloudId !== ""
            || ZaloClient.conversationModel.rowCount() > 0)

    readonly property string copyShortcut: ZaloClient.shortcuts.primaryText("edit.copy")
    readonly property string undoShortcut: ZaloClient.shortcuts.primaryText("edit.undo")
    ViewerDriver {
        id: viewer
        source: ImageViewerState
        canvas: annotationCanvas
        video.output: videoOut.item ? (videoOut.item as ZVideoView).output : null
        onHomeRequested: { photo.x = 0; photo.y = 0; }
        onFocusRequested: root.forceActiveFocus()
        onSaveRequested: root.openSaveDialog()
    }
    function openSaveDialog(): void {
        saveDialog.currentFile = viewer.suggestedFile();
        saveDialog.open();
    }
    function wheelZoom(deltaY: real): void { ImageViewerState.wheelZoom(deltaY); }
    function retryCurrentMedia(): void { viewer.retry(); }
    property bool backgroundPopupOpen: false
    Loader {
        id: backgroundLoader
        active: root.backgroundPopupOpen
        source: active ? Qt.resolvedUrl("DrawingBackgroundPopup.qml") : ""
        onLoaded: (item as DrawingBackgroundPopup).open()
    }
    Connections {
        target: backgroundLoader.item
        ignoreUnknownSignals: true
        function onClosedRequested(): void {
            root.backgroundPopupOpen = false;
        }
    }
    Connections {
        target: ZaloClient.mediaSaver
        function onDrawingReady(url: string): void {
            root.backgroundPopupOpen = false;
            ImageViewerState.setComposingBackground(url);
        }
    }
    Component.onCompleted: root.forceActiveFocus()
    Keys.onPressed: function(event: KeyEvent): void { event.accepted = viewer.pressKey(event.key, event.modifiers); }

    MouseArea {
        anchors.fill: root
        hoverEnabled: true
        acceptedButtons: Qt.AllButtons
        onWheel: function(wheel: WheelEvent): void {
            wheel.accepted = true;
            viewer.rollWheel(wheel.angleDelta.y, wheel.pixelDelta.y, wheel.phase, wheel.modifiers);
        }
        onClicked: function(mouse: MouseEvent): void {
            if (mouse.button !== Qt.LeftButton) return;
            if (root.screenshotMode && annotationCanvas.drawing) return;
            viewer.close();
        }
    }

    Item {
        id: stage
        anchors.top: topBar.bottom
        anchors.bottom: videoControls.visible ? videoControls.top : (strip.visible ? strip.top : root.bottom)
        anchors.left: root.left
        anchors.right: root.right
        anchors.topMargin: annotationBarLoader.visible ? Theme.dp64 : 16
        anchors.bottomMargin: (root.screenshotMode && annotationCanvas.drawing) ? Theme.dp48 : 16
        anchors.leftMargin: 16
        anchors.rightMargin: 16
        clip: true

        Item {
            id: photo
            visible: !root.isVideo
            width: stage.width
            height: stage.height
            readonly property string animSourceText: TextUtils.urlText(animPhoto.source)
            readonly property bool animReady: animSourceText !== "" && animPhoto.status === Image.Ready
            readonly property real paintedWidth: animReady ? animPhoto.paintedWidth
                                              : previewPhoto.shown ? previewPhoto.paintedWidth : stillPhoto.paintedWidth
            readonly property real paintedHeight: animReady ? animPhoto.paintedHeight
                                               : previewPhoto.shown ? previewPhoto.paintedHeight : stillPhoto.paintedHeight
            readonly property int status: animReady ? Image.Ready
                                          : (animSourceText !== "" && animPhoto.status === Image.Loading) ? Image.Loading
                                          : stillPhoto.status
            scale: root.zoom
            rotation: viewer.angle
            Behavior on scale { NumberAnimation { duration: 120; easing.type: Easing.OutCubic } }
            Behavior on rotation { NumberAnimation { duration: 160; easing.type: Easing.OutCubic } }

            Image {
                id: stillPhoto
                objectName: "viewerStillPhoto"
                anchors.fill: parent
                autoTransform: true
                visible: !photo.animReady
                source: root.screenshotMode ? ZaloClient.screenshot.previewUrl
                        : (!root.isVideo && !viewer.reloading ? TextUtils.mediaSourceUrl(root.currentUrl) : "")
                asynchronous: true
                cache: false
                fillMode: Image.PreserveAspectFit
                smooth: true
                mipmap: true
                sourceSize.width: root.screenshotMode ? 2048 : (root.fullResDecode ? 0 : root.decodeSide)
                sourceSize.height: root.screenshotMode ? 2048 : (root.fullResDecode ? 0 : root.decodeSide)
            }

            Image {
                id: previewPhoto
                objectName: "viewerPreviewPhoto"
                readonly property bool shown: previewPhoto.status === Image.Ready
                anchors.fill: photo
                autoTransform: true
                visible: previewPhoto.shown
                source: photo.status === Image.Error ? TextUtils.mediaSourceUrl(viewer.preview) : ""
                asynchronous: true
                cache: false
                fillMode: Image.PreserveAspectFit
                smooth: true
                mipmap: true
                sourceSize.width: root.decodeSide
                sourceSize.height: root.decodeSide
            }

            AnimatedImage {
                id: animPhoto
                anchors.fill: parent
                source: (!root.isVideo && !viewer.reloading && viewer.animated && root.currentUrl !== "") ? root.currentUrl : ""
                asynchronous: true
                cache: false
                smooth: true
                fillMode: Image.PreserveAspectFit
                playing: status === Image.Ready && root.visible && !root.annotating && UiWindow.showing
                visible: status === Image.Ready
            }

            MouseArea {
                anchors.centerIn: parent
                width: photo.paintedWidth
                height: photo.paintedHeight
                acceptedButtons: Qt.LeftButton
                enabled: !annotationCanvas.drawing
                cursorShape: root.zoom > 1.0 ? (dragHandler.active ? Qt.ClosedHandCursor : Qt.OpenHandCursor) : Qt.ArrowCursor
                onDoubleClicked: ImageViewerState.toggleZoom()
            }
            DragHandler {
                id: dragHandler
                enabled: !root.isVideo && root.zoom > 1.0 && !annotationCanvas.drawing
                target: photo
            }

            AnnotationCanvasItem {
                id: annotationCanvas
                objectName: "imageViewerAnnotationCanvas"
                anchors.centerIn: photo
                width: photo.paintedWidth
                height: photo.paintedHeight
                visible: !root.isVideo && photo.status === Image.Ready && (root.screenshotMode || root.annotating || root.strokeCount > 0)
                z: 2
                screenshot: root.screenshotMode ? ZaloClient.screenshot : null
                annotating: root.annotating
                onTextRequested: root.openTextInputDialog()
            }
        }

        Loader {
            id: videoOut
            visible: root.isVideo
            anchors.fill: parent
            active: root.isVideo && ZaloClient.multimediaAvailable
            source: active ? "../common/ZVideoView.qml" : ""
        }

        Loader {
            anchors.fill: videoOut
            active: videoOut.active
            sourceComponent: MouseArea {
                id: videoTap
                cursorShape: Qt.PointingHandCursor
                onClicked: viewer.video.toggle()

                Rectangle {
                    visible: !viewer.video.playing && !viewer.video.failed
                    anchors.centerIn: videoTap
                    width: Theme.dp64
                    height: Theme.dp64
                    radius: width / 2
                    color: "#99000000"
                    ZIcon { anchors.centerIn: parent; name: "play"; size: 32; color: "#FFFFFF" }
                }
            }
        }

        PinchHandler {
            id: zoomPinch
            acceptedDevices: PointerDevice.TouchScreen
            enabled: !root.isVideo && !annotationCanvas.drawing
            target: null
            property real startZoom: 1.0
            onActiveChanged: {
                if (zoomPinch.active) zoomPinch.startZoom = root.zoom;
            }
            onScaleChanged: {
                if (zoomPinch.active) ImageViewerState.setZoom(zoomPinch.startZoom * zoomPinch.scale);
            }
        }

        TapHandler {
            acceptedDevices: PointerDevice.TouchScreen
            enabled: !root.isVideo && !annotationCanvas.drawing
            onDoubleTapped: ImageViewerState.toggleZoom()
        }

        DragHandler {
            id: swipeDrag
            acceptedDevices: PointerDevice.TouchScreen
            enabled: !root.isVideo && !annotationCanvas.drawing && root.zoom <= 1.0 && root.count > 1
            target: null
            yAxis.enabled: false
            property real travel: 0
            onTranslationChanged: {
                if (swipeDrag.active) swipeDrag.travel = swipeDrag.translation.x;
            }
            onActiveChanged: {
                if (swipeDrag.active) return;
                if (Math.abs(swipeDrag.travel) > Theme.dp(80)) viewer.go(swipeDrag.travel < 0 ? 1 : -1);
                swipeDrag.travel = 0;
            }
        }

        ZBusyIndicator {
            anchors.centerIn: parent
            visible: (!root.isVideo && photo.status === Image.Loading) || (root.isVideo && viewer.video.loading)
            running: visible && (Window.window ? (Window.window.visible && Window.window.visibility !== Window.Minimized) : true)
        }
        Rectangle {
            objectName: "viewerPreviewNotice"
            visible: previewPhoto.shown
            anchors.fill: failureNotice
            anchors.margins: -Theme.dp10
            radius: Theme.radiusLarge
            color: "#A6000000"
        }
        Loader {
            id: failureNotice
            anchors.horizontalCenter: stage.horizontalCenter
            y: previewPhoto.shown ? stage.height - failureNotice.height - Theme.dp16 : (stage.height - failureNotice.height) / 2
            active: (!root.isVideo && photo.status === Image.Error) || (root.isVideo && viewer.video.failed)
            sourceComponent: ColumnLayout {
                spacing: 10
                ZText {
                    Layout.alignment: Qt.AlignHCenter
                    text: previewPhoto.shown ? viewer.previewNotice : viewer.failure
                    color: "#CFD3D8"
                    font.pixelSize: Theme.fontBodyLarge
                }
                ZButton {
                    objectName: "imageViewerRetryButton"
                    visible: (!root.isVideo || ZaloClient.multimediaAvailable) && root.currentUrl !== ""
                    variant: "primary"
                    Layout.alignment: Qt.AlignHCenter
                    text: I18n.t("Thử lại", "Retry")
                    onClicked: root.retryCurrentMedia()
                }
            }
        }

        ListModel {
            id: navStepModel
            ListElement { step: -1; icon: "chevron_left"; atLeft: true }
            ListElement { step: 1; icon: "chevron_right"; atLeft: false }
        }
        Repeater {
            model: navStepModel
            ZIconButton {
                id: navBtn
                required property int step
                required property string icon
                required property bool atLeft
                overlayStyle: true
                visible: root.count > 1
                width: Theme.dp44
                height: Theme.dp44
                anchors.verticalCenter: stage.verticalCenter
                x: navBtn.atLeft ? 0 : stage.width - width
                iconName: navBtn.icon
                iconSize: 24
                color: "#24FFFFFF"
                hoverColor: "#47FFFFFF"
                onClicked: viewer.go(navBtn.step)
            }
        }
    }

    Loader {
        id: videoControls
        active: root.isVideo
        visible: active
        anchors.bottom: strip.visible ? strip.top : root.bottom
        anchors.bottomMargin: strip.visible ? Theme.dp8 : Theme.dp16
        anchors.horizontalCenter: root.horizontalCenter
        width: Math.min(root.width - Theme.dp48, Theme.dp(640))
        height: Theme.dp44
        sourceComponent: Rectangle {
            id: videoBar
            radius: height / 2
            color: "#A6000000"
            MouseArea { anchors.fill: videoBar }

            RowLayout {
                anchors.fill: videoBar
                anchors.leftMargin: Theme.dp12
                anchors.rightMargin: Theme.dp14
                spacing: Theme.dp10

                ZIconButton {
                    overlayStyle: true
                    iconName: viewer.video.playing ? "pause" : "play"
                    onClicked: viewer.video.toggle()
                }

                ZText {
                    text: TextUtils.clockText(viewer.video.position / 1000) + " / " + TextUtils.clockText(viewer.video.duration / 1000)
                    color: "#E5E7EB"
                    font.pixelSize: Theme.fontSmall
                }

                ZSlider {
                    id: seekSlider
                    Layout.fillWidth: true
                    from: 0
                    to: Math.max(1, viewer.video.duration)
                    value: pressed ? value : viewer.video.position
                    onMoved: viewer.video.seek(value)
                    background: Rectangle {
                        id: seekTrack
                        x: seekSlider.leftPadding
                        y: seekSlider.topPadding + seekSlider.availableHeight / 2 - height / 2
                        implicitWidth: Theme.dp(200)
                        implicitHeight: Theme.dp4
                        width: seekSlider.availableWidth
                        height: implicitHeight
                        radius: height / 2
                        color: "#40FFFFFF"
                        Rectangle {
                            width: seekSlider.visualPosition * seekTrack.width
                            height: seekTrack.height
                            color: Theme.zaloBlue
                            radius: height / 2
                        }
                    }
                    handle: Rectangle {
                        x: seekSlider.leftPadding + seekSlider.visualPosition * (seekSlider.availableWidth - width)
                        y: seekSlider.topPadding + seekSlider.availableHeight / 2 - height / 2
                        implicitWidth: Theme.dp12
                        implicitHeight: Theme.dp12
                        radius: width / 2
                        color: "#FFFFFF"
                    }
                }

                ZIconButton {
                    overlayStyle: true
                    iconName: viewer.video.muted ? "volume_off" : "volume"
                    onClicked: viewer.video.toggleMuted()
                }
            }
        }
    }

    Rectangle {
        id: topBar
        anchors.top: root.top
        anchors.left: root.left
        anchors.right: root.right
        height: Theme.dp56
        color: "#59000000"
        MouseArea { anchors.fill: parent }

        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: Theme.dp20
            anchors.rightMargin: Theme.dp12
            spacing: Theme.dp6

            ColumnLayout {
                spacing: 0
                Layout.fillWidth: true
                Layout.minimumWidth: Theme.dp60
                ZText {
                    text: viewer.title
                    color: "#FFFFFF"
                    font.pixelSize: Theme.fontBodyLarge
                    font.weight: Font.DemiBold
                    elide: Text.ElideRight
                    Layout.fillWidth: true
                }
                ZText {
                    text: viewer.subtitle
                    color: "#AEB4BC"
                    font.pixelSize: Theme.fontSmall
                    elide: Text.ElideRight
                    Layout.fillWidth: true
                }
            }

            ZText {
                visible: root.count > 1
                text: (ImageViewerState.index + 1) + " / " + root.count
                color: "#CFD3D8"
                Layout.rightMargin: Theme.dp12
            }

            component ToolButtonIcon: ZIconButton {
                id: tb
                property bool active: false
                width: Theme.dp36
                height: Theme.dp36
                Layout.preferredWidth: Theme.dp36
                Layout.preferredHeight: Theme.dp36
                iconSize: 20
                overlayStyle: true
                color: tb.active ? Theme.zaloBlue : ThemeManager.hoverClearColor
                hoverMuted: tb.active
                tooltipDelay: 400
            }

            component ToolButtonLabel: ZButton {
                id: tl
                property string tip: ""
                variant: "overlayFlat"
                opacity: tl.enabled ? 1.0 : 0.45
                ZLazyTip {
                    host: tl
                    shown: tl.hovered && tl.enabled && tl.tip !== ""
                    openDelay: 400
                    text: tl.tip
                }
            }

            Flickable {
                objectName: "imageViewerToolsFlick"
                visible: !viewer.multiSelect
                Layout.fillWidth: true
                Layout.preferredWidth: toolsStrip.implicitWidth
                Layout.minimumWidth: 0
                Layout.preferredHeight: Theme.dp36
                Layout.maximumWidth: toolsStrip.implicitWidth
                clip: true
                contentWidth: toolsStrip.implicitWidth
                contentHeight: Theme.dp36
                flickableDirection: Flickable.HorizontalFlick
                boundsBehavior: Flickable.StopAtBounds
                interactive: contentWidth > width

                Row {
                    id: toolsStrip
                    objectName: "imageViewerToolsStrip"
                    height: Theme.dp36
                    spacing: Theme.dp4

                    ToolButtonIcon { visible: !root.isVideo; iconName: "zoom_out"; tooltip: I18n.t("Thu nhỏ (− hoặc Ctrl+cuộn chuột)", "Zoom out (− or Ctrl+scroll)"); onClicked: ImageViewerState.zoomBy(0.8) }
                    ToolButtonLabel { visible: !root.isVideo; text: Math.round(root.zoom * 100) + "%"; tip: I18n.t("Vừa khung (0)", "Fit (0)"); onClicked: ImageViewerState.fitView() }
                    ToolButtonIcon { visible: !root.isVideo; iconName: "zoom_in"; tooltip: I18n.t("Phóng to (+ hoặc Ctrl+cuộn chuột)", "Zoom in (+ or Ctrl+scroll)"); onClicked: ImageViewerState.zoomBy(1.25) }
                    ToolButtonIcon { visible: !root.isVideo && !root.screenshotMode; iconName: "rotate"; tooltip: I18n.t("Xoay (R)", "Rotate (R)"); onClicked: ImageViewerState.rotate(90) }
                    ToolButtonIcon {
                        visible: !root.isVideo
                        iconName: "edit"
                        active: root.annotating
                        tooltip: root.annotating ? I18n.t("Ẩn thanh công cụ vẽ", "Hide drawing tools") : I18n.t("Vẽ & Ghi chú", "Annotate")
                        onClicked: viewer.showTools(!root.annotating)
                    }
                    ToolButtonIcon {
                        objectName: "screenshotCopyButton"
                        visible: !root.isVideo
                        iconName: "copy"
                        tooltip: root.screenshotMode
                            ? I18n.t("Sao chép ảnh chụp (" + root.copyShortcut + ")", "Copy screenshot (" + root.copyShortcut + ")")
                            : (root.strokeCount > 0 ? I18n.t("Sao chép ảnh kèm ghi chú (" + root.copyShortcut + ")", "Copy picture with notes (" + root.copyShortcut + ")") : I18n.t("Sao chép ảnh (" + root.copyShortcut + ")", "Copy picture (" + root.copyShortcut + ")"))
                        onClicked: viewer.copy()
                    }
                    ToolButtonIcon {
                        visible: !root.isVideo && !root.screenshotMode
                        iconName: "print"
                        tooltip: I18n.t("In ảnh (Ctrl+P)", "Print picture (Ctrl+P)")
                        onClicked: viewer.print()
                    }
                    ToolButtonIcon {
                        visible: !root.screenshotMode && ImageViewerState.composing
                        iconName: "image"
                        tooltip: I18n.t("Đổi nền bản vẽ: chọn màu hoặc ảnh từ máy", "Change the drawing background: a colour or a picture from this computer")
                        onClicked: root.backgroundPopupOpen = true
                    }
                    ToolButtonLabel {
                        objectName: "imageViewerAttachAction"
                        visible: !root.screenshotMode && (ImageViewerState.composing || (ImageViewerState.draftUrl !== "" && root.strokeCount > 0))
                        active: true
                        text: I18n.t("Thêm vào tin nhắn", "Add to message")
                        tip: I18n.t("Gửi bản vẽ kèm tin nhắn đang soạn", "Attach this drawing to the message you are writing")
                        onClicked: viewer.compose()
                    }
                    ToolButtonIcon {
                        visible: root.count > 1
                        iconName: "check"
                        active: ImageViewerState.selectionMode
                        tooltip: I18n.t("Chọn nhiều ảnh và video", "Select several pictures and videos")
                        onClicked: ImageViewerState.setSelectionMode(!ImageViewerState.selectionMode)
                    }
                    ToolButtonIcon {
                        objectName: "screenshotSaveButton"
                        iconName: "download"
                        tooltip: root.isVideo ? I18n.t("Lưu video (Ctrl+S)", "Save video (Ctrl+S)")
                                          : I18n.t("Lưu ảnh (Ctrl+S)", "Save picture (Ctrl+S)")
                        onClicked: root.openSaveDialog()
                    }
                    ToolButtonLabel {
                        objectName: "screenshotDraftButton"
                        visible: root.screenshotMode
                        enabled: root.canSendOrDraft
                        text: I18n.t("Đưa vào ô soạn thảo", "Add to composer")
                        tip: I18n.t("Đưa ảnh chụp vào ô soạn thảo tin nhắn", "Add screenshot to message composer")
                        onClicked: ZaloClient.screenshot.addToDraft()
                    }
                    ToolButtonLabel {
                        id: sendNowButton
                        objectName: "screenshotSendButton"
                        width: Math.max(Theme.dp(72), sendNowButton.implicitWidth)
                        visible: root.screenshotMode
                        active: true
                        enabled: root.canSendOrDraft
                        text: I18n.t("Gửi ngay", "Send now")
                        tip: I18n.t("Gửi ảnh chụp vào cuộc trò chuyện hiện tại", "Send screenshot to current chat")
                        onClicked: ZaloClient.screenshot.sendToChat()
                    }
                }
            }
            Loader {
                id: multiLoader
                active: viewer.multiSelect
                visible: active
                Layout.fillWidth: true
                Layout.minimumWidth: 0
                Layout.preferredHeight: Theme.dp36
                Layout.maximumWidth: multiLoader.implicitWidth
                sourceComponent: Flickable {
                    objectName: "imageViewerMultiFlick"
                    implicitWidth: multiTools.implicitWidth
                    clip: true
                    contentWidth: multiTools.implicitWidth
                    contentHeight: Theme.dp36
                    flickableDirection: Flickable.HorizontalFlick
                    boundsBehavior: Flickable.StopAtBounds
                    interactive: contentWidth > width

                    Row {
                        id: multiTools
                        height: Theme.dp36
                        spacing: Theme.dp4

                        ZText {
                            width: implicitWidth
                            height: Theme.dp36
                            verticalAlignment: Text.AlignVCenter
                            text: I18n.t("Đã chọn " + ImageViewerState.selectedCount, "Selected " + ImageViewerState.selectedCount)
                            color: "#FFFFFF"
                            leftPadding: Theme.dp6
                            rightPadding: Theme.dp6
                        }
                        ToolButtonLabel {
                            objectName: "selectAllAction"
                            text: I18n.t("Chọn tất cả", "Select all")
                            tip: I18n.t("Chọn tất cả ảnh và video", "Select all pictures and videos")
                            onClicked: ImageViewerState.selectAll()
                        }
                        ToolButtonLabel {
                            objectName: "downloadSelectedAction"
                            text: I18n.t("Tải xuống (" + ImageViewerState.selectedCount + ")", "Download (" + ImageViewerState.selectedCount + ")")
                            tip: I18n.t("Tải các mục đã chọn về máy", "Download the selected items")
                            onClicked: viewer.downloadSelected()
                        }
                        ToolButtonLabel {
                            objectName: "clearSelectionAction"
                            text: I18n.t("Bỏ chọn", "Clear")
                            tip: I18n.t("Bỏ chọn tất cả", "Clear the selection")
                            onClicked: ImageViewerState.clearSelection()
                        }
                        ToolButtonLabel {
                            objectName: "doneSelectionAction"
                            active: true
                            text: I18n.t("Xong", "Done")
                            tip: I18n.t("Thoát chế độ chọn", "Leave selection mode")
                            onClicked: ImageViewerState.setSelectionMode(false)
                        }
                    }
                }
            }
            ToolButtonIcon {
                objectName: "screenshotPreviewCloseButton"
                iconName: "close"
                tooltip: I18n.t("Đóng (Esc)", "Close (Esc)")
                onClicked: viewer.close()
            }
        }
    }

    ImageViewerThumbStrip {
        id: strip
        visible: root.count > 1
        anchors.bottom: root.bottom
        anchors.bottomMargin: Theme.dp12
        anchors.horizontalCenter: root.horizontalCenter
        width: Math.min(root.width - Theme.dp48, root.count * Theme.dp64)
        onThumbClicked: function(index: int, modifiers: int): void {
            viewer.pickThumb(index, modifiers);
        }
    }

    ZFilePicker {
        id: saveDialog
        title: viewer.saveTitle
        fileMode: ZFilePicker.SaveFile
        nameFilters: viewer.saveFilters
        onAccepted: viewer.saveTo(saveDialog.selectedFile)
    }

    Loader {
        id: annotationBarLoader
        anchors.top: topBar.bottom
        anchors.topMargin: Theme.dp10
        anchors.horizontalCenter: root.horizontalCenter
        z: 10
        active: root.annotating && !root.isVideo
        visible: active
        sourceComponent: ImageViewerAnnotateBar {
            maxBarWidth: root.width - Theme.dp24
            currentTool: annotationCanvas.tool
            drawHex: annotationCanvas.strokeColor
            strokeCount: root.strokeCount
            undoShortcut: root.undoShortcut
            screenshotMode: root.screenshotMode
            styledFrame: ZaloClient.screenshot.styledFrame
            canUndo: ZaloClient.screenshot.canUndo
            canReset: ZaloClient.screenshot.canReset
            onToolSelected: function(tool: string): void { viewer.pickTool(tool); }
            onColorSelected: function(hex: string): void {
                annotationCanvas.strokeColor = hex;
            }
            onUndoRequested: annotationCanvas.undo()
            onClearRequested: annotationCanvas.clearStrokes()
            onStyledFrameToggled: ZaloClient.screenshot.styledFrame = !ZaloClient.screenshot.styledFrame
            onResetRequested: viewer.resetEdits()
            onDoneRequested: viewer.showTools(false)
        }
    }

    Rectangle {
        objectName: "screenshotModeHint"
        visible: root.screenshotMode && annotationCanvas.drawing
        anchors.bottom: root.bottom
        anchors.bottomMargin: Theme.dp12
        anchors.horizontalCenter: root.horizontalCenter
        z: 10
        radius: height / 2
        color: "#CC141414"
        border.color: "#26FFFFFF"
        border.width: 1
        implicitWidth: Math.min(root.width - Theme.dp32, hintText.implicitWidth + Theme.dp24)
        implicitHeight: Theme.dp28

        ZText {
            id: hintText
            anchors.centerIn: parent
            width: Math.min(implicitWidth, root.width - Theme.dp56)
            horizontalAlignment: Text.AlignHCenter
            elide: Text.ElideRight
            text: ZaloClient.screenshot.hintText(annotationCanvas.tool, ZaloClient.screenshot.captureMode,
                                                 ZaloClient.screenshot.hasCrop, I18n.currentLanguage === "en")
            color: "#E5E7EB"
            font.pixelSize: Theme.fontCaption
        }
    }

    function openTextInputDialog(): void {
        textInputDialogLazy.open();
    }
    LazyPopup {
        id: textInputDialogLazy
        destroyOnClose: true
        ZConfirmDialog {
            id: textInputDialog
            maxWidth: 300
            title: I18n.t("Nhập ghi chú", "Enter note")
            okText: I18n.t("Thêm", "Add")
            onOpened: annotationField.forceActiveFocus()
            ZTextField {
                id: annotationField
                Layout.fillWidth: true
                placeholderText: I18n.t("Nội dung ghi chú...", "Note text...")
                onAccepted: textInputDialog.accept()
            }
            onAccepted: {
                annotationCanvas.addText(annotationField.text);
                annotationField.text = "";
            }
            onRejected: annotationField.text = ""
        }
    }
}

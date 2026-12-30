pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Rectangle {
    id: root
    objectName: "imageViewerRoot"
    color: "#EB000000"
    focus: true

    readonly property bool screenshotMode: ZaloClient.screenshot.previewOpen
    readonly property int count: root.screenshotMode ? 0 : ImageViewerState.count
    readonly property bool multiSelect: !root.screenshotMode && ImageViewerState.selectedCount > 0
    readonly property string currentUrl: ImageViewerState.currentUrl
    readonly property bool isVideo: !root.screenshotMode && ImageViewerState.currentIsVideo
    readonly property bool isAnimated: !root.screenshotMode && ImageViewerState.currentIsAnimated
    property real zoom: ImageViewerState.zoom
    onZoomChanged: {
        if (Math.abs(ImageViewerState.zoom - root.zoom) > 1e-9) ImageViewerState.setZoom(root.zoom);
    }
    readonly property bool fullResDecode: ImageViewerState.fullResDecode
    readonly property int decodeSide: Math.max(512, Math.ceil(Math.max(stage.width, stage.height) * Screen.devicePixelRatio))
    readonly property real angle: root.screenshotMode ? 0 : ImageViewerState.angle
    property bool annotating: ImageViewerState.annotating
    onAnnotatingChanged: {
        if (!root.screenshotMode && ImageViewerState.annotating !== root.annotating)
            ImageViewerState.annotating = root.annotating;
    }
    readonly property alias currentDrawTool: annotationCanvas.tool
    readonly property int strokeCount: annotationCanvas.strokeCount
    readonly property bool canSendOrDraft: ZaloClient.isLoggedIn
        && (ZaloClient.currentConversationId !== ""
            || ZaloClient.myCloudId !== ""
            || ZaloClient.conversationModel.rowCount() > 0)
    property string pendingSaveDest: ""
    readonly property bool wheelBrowses: root.count > 1 && !root.annotating && root.strokeCount === 0

    readonly property string copyShortcut: ZaloClient.shortcuts.primaryText("edit.copy")
    readonly property string undoShortcut: ZaloClient.shortcuts.primaryText("edit.undo")
    function syncScreenshotState(): void {
        root.stopVideo();
        ZaloClient.screenshot.darkBackdrop = ThemeManager.isDarkMode;
        ImageViewerState.fitView();
        root.annotating = true;
        annotationCanvas.tool = ZaloClient.screenshot.captureMode === "window_region" ? "crop" : "none";
        root.forceActiveFocus();
    }
    function showDrawTools(shown: bool): void {
        root.annotating = shown;
        if (root.screenshotMode && !shown) annotationCanvas.tool = "none";
    }
    function closeViewer(): void {
        root.stopVideo();
        if (root.screenshotMode) {
            ZaloClient.screenshot.closePreview();
        } else {
            ImageViewerState.close();
        }
    }
    function openSaveDialog(): void {
        saveDialog.currentFile = root.screenshotMode
            ? ZaloClient.files.timestampedFileUrl("zalos-screenshot.png")
            : ZaloClient.mediaSaver.viewerSaveUrl(root.currentUrl, root.strokeCount > 0, root.isVideo);
        saveDialog.open();
    }
    function copyCurrentImage(): void {
        if (!annotationCanvas.copyEdited(root.currentUrl, root.isVideo, ZaloClient.mediaSaver.annotatedImagePath(), root.angle))
            ZaloClient.mediaSaver.copyImage(root.currentUrl);
    }
    function printCurrentImage(): void {
        if (root.strokeCount > 0 && !root.isVideo) {
            annotationCanvas.exportAnnotatedImage("print", root.currentUrl, ZaloClient.mediaSaver.annotatedImagePath(), "", root.angle);
        } else {
            ZaloClient.printMedia(root.currentUrl);
        }
    }
    function finishComposing(): void {
        if (root.strokeCount === 0) {
            ZaloClient.showNotice(I18n.t("Hãy vẽ gì đó trước khi thêm vào tin nhắn.", "Draw something before adding it to the message."));
            return;
        }
        annotationCanvas.exportAnnotatedImage("compose", root.currentUrl, ZaloClient.mediaSaver.doodlePath(), "", root.angle);
    }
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
    Connections {
        target: ThemeManager
        function onDarkModeChanged(): void {
            if (root.screenshotMode) ZaloClient.screenshot.darkBackdrop = ThemeManager.isDarkMode;
        }
    }
    Connections {
        target: ImageViewerState
        function onAnnotatingChanged(): void {
            if (!root.screenshotMode && root.annotating !== ImageViewerState.annotating)
                root.annotating = ImageViewerState.annotating;
        }
        function onViewResetRequested(): void {
            photo.x = 0;
            photo.y = 0;
        }
        function onZoomChanged(): void {
            if (Math.abs(root.zoom - ImageViewerState.zoom) > 1e-9) root.zoom = ImageViewerState.zoom;
            if (ImageViewerState.zoom <= 1.0) {
                photo.x = 0;
                photo.y = 0;
            }
        }
    }
    function thumbClicked(index: int, modifiers: int): void {
        if (ImageViewerState.selectionMode || (modifiers & (Qt.ControlModifier | Qt.ShiftModifier)) !== 0) {
            ImageViewerState.toggleSelected(index);
            return;
        }
        root.stopVideo();
        ImageViewerState.index = index;
        root.resetView();
    }
    function downloadSelected(): void {
        ZaloClient.mediaSaver.saveBatch(ImageViewerState.entries.saveItems(ImageViewerState.selectedIndexes));
    }
    property ZMediaPlayer videoPlayer: null
    readonly property bool videoPlaying: !!videoPlayer && videoPlayer.playbackState === ZMediaPlayer.PlayingState
    readonly property bool videoLoading: ImageViewerState.videoFetching || (root.videoPlayer !== null && (root.videoPlayer.mediaStatus === ZMediaPlayer.LoadingMedia
                                                           || root.videoPlayer.mediaStatus === ZMediaPlayer.BufferingMedia))
    readonly property bool videoFailed: (root.isVideo && !ZaloClient.multimediaAvailable)
                                        || ImageViewerState.videoFetchError
                                        || (root.videoPlayer !== null && root.videoPlayer.hasError)
    readonly property bool videoMuted: !videoPlayer || videoPlayer.muted
    readonly property real videoPosition: videoPlayer ? videoPlayer.position : 0
    readonly property real videoDuration: videoPlayer ? videoPlayer.duration : 0
    readonly property bool videoSeekable: !!videoPlayer && videoPlayer.seekable

    function resetView(): void {
        annotationCanvas.cancelPendingExports();
        ImageViewerState.resetViewState();
        annotationCanvas.clearStrokes();
    }
    function go(delta: int): void {
        if (count < 2) return;
        stopVideo();
        ImageViewerState.index = (ImageViewerState.index + delta + count) % count;
        resetView();
    }
    function wheelZoom(deltaY: real): void {
        ImageViewerState.wheelZoom(deltaY);
    }
    function toggleVideoPlayback(): void {
        if (!root.isVideo || !videoPlayer) return;
        if (videoPlayer.playbackState === ZMediaPlayer.PlayingState) videoPlayer.pause();
        else videoPlayer.play();
    }
    property bool reloading: false
    function retryCurrentMedia(): void {
        if (root.currentUrl === "") return;
        if (root.isVideo) {
            root.releaseVideo();
            root.loadVideo();
            return;
        }
        root.reloading = true;
        root.reloading = false;
    }
    function startVideo(): void {
        if (ZaloClient.appLock.locked) videoPlayer.pause();
        else videoPlayer.play();
    }
    function stopVideo(): void { if (videoPlayer) videoPlayer.stop(); }
    function releaseVideo(): void {
        ImageViewerState.resetVideoFetch();
        if (!videoPlayer) return;
        videoPlayer.stop();
        videoPlayer.source = "";
    }
    function loadVideo(): void {
        if (!ZaloClient.multimediaAvailable) return;
        ImageViewerState.beginVideoFetch();
        ZaloClient.files.prepareVideo(root.currentUrl);
    }

    onCurrentUrlChanged: {
        annotationCanvas.cancelPendingExports();
        root.stopVideo();
        if (root.isVideo && root.currentUrl !== "") {
            root.loadVideo();
        } else if (videoPlayer) {
            releaseVideo();
            videoPlayer.destroy();
            videoPlayer = null;
        }
    }

    onScreenshotModeChanged: {
        if (root.screenshotMode) {
            root.syncScreenshotState();
        } else {
            root.annotating = ImageViewerState.annotating;
            annotationCanvas.tool = "pen";
        }
    }

    Component.onCompleted: {
        forceActiveFocus();
        if (root.screenshotMode) {
            root.syncScreenshotState();
        } else if (root.isVideo && root.currentUrl !== "") {
            root.loadVideo();
        }
    }
    Component.onDestruction: releaseVideo()
    Keys.onEscapePressed: root.closeViewer()
    Keys.onLeftPressed: go(-1)
    Keys.onRightPressed: go(1)
    Keys.onPressed: function(event: KeyEvent): void {
        if (event.key === Qt.Key_Space && root.isVideo) { root.toggleVideoPlayback(); event.accepted = true; }
        else if (event.key === Qt.Key_Plus || event.key === Qt.Key_Equal) { ImageViewerState.zoomBy(1.25); event.accepted = true; }
        else if (event.key === Qt.Key_Minus) { ImageViewerState.zoomBy(0.8); event.accepted = true; }
        else if (event.key === Qt.Key_0) { ImageViewerState.fitView(); event.accepted = true; }
        else if (event.key === Qt.Key_R && !root.isVideo && !root.screenshotMode) { ImageViewerState.rotate((event.modifiers & Qt.ShiftModifier) ? -90 : 90); event.accepted = true; }
        else if ((event.modifiers & Qt.ControlModifier) && event.key === Qt.Key_C && !root.isVideo) { root.copyCurrentImage(); event.accepted = true; }
        else if ((event.modifiers & Qt.ControlModifier) && event.key === Qt.Key_P && !root.isVideo && !root.screenshotMode) { root.printCurrentImage(); event.accepted = true; }
        else if ((event.modifiers & Qt.ControlModifier) && event.key === Qt.Key_S) { root.openSaveDialog(); event.accepted = true; }
        else if ((event.modifiers & Qt.ControlModifier) && event.key === Qt.Key_Z && (root.screenshotMode || root.annotating)) {
            annotationCanvas.undo();
            event.accepted = true;
        }
    }

    Component {
        id: videoPlayerComponent
        ZMediaPlayer {
            muted: false
            videoOutput: videoOut.item ? (videoOut.item as ZVideoView).output : null
        }
    }

    Connections {
        target: ZaloClient.files
        function onVideoReady(originalUrl: string, localFileUrl: string, error: string): void {
            if (!root.isVideo) return;
            const file = ImageViewerState.finishVideoFetch(originalUrl, localFileUrl, error);
            if (file === "") return;
            if (!root.videoPlayer) root.videoPlayer = videoPlayerComponent.createObject(root) as ZMediaPlayer;
            if (!root.videoPlayer) return;
            root.videoPlayer.source = file;
            root.startVideo();
        }
    }

    Connections {
        target: ZaloClient.appLock
        function onLockedChanged(): void {
            if (ZaloClient.appLock.locked && root.videoPlaying) root.videoPlayer.pause();
        }
    }

    MouseArea {
        anchors.fill: root
        hoverEnabled: true
        acceptedButtons: Qt.AllButtons
        onWheel: function(wheel: WheelEvent): void {
            wheel.accepted = true;
            if (!root.wheelBrowses || (wheel.modifiers & Qt.ControlModifier) !== 0) {
                root.wheelZoom(wheel.angleDelta.y);
                return;
            }
            const step = ImageViewerState.wheelStep(wheel.angleDelta.y, wheel.pixelDelta.y, wheel.phase);
            if (step !== 0) root.go(step);
        }
        onClicked: function(mouse: MouseEvent): void {
            if (mouse.button !== Qt.LeftButton) return;
            if (root.screenshotMode && annotationCanvas.drawing) return;
            root.closeViewer();
        }
    }

    Item {
        id: stage
        anchors.top: topBar.bottom
        anchors.bottom: videoControls.visible ? videoControls.top : (strip.visible ? strip.top : root.bottom)
        anchors.left: root.left
        anchors.right: root.right
        anchors.topMargin: annotationBarLoader.visible ? Theme.dp(64) : 16
        anchors.bottomMargin: (root.screenshotMode && annotationCanvas.drawing) ? Theme.dp(48) : 16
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
            readonly property real paintedWidth: animReady ? animPhoto.paintedWidth : stillPhoto.paintedWidth
            readonly property real paintedHeight: animReady ? animPhoto.paintedHeight : stillPhoto.paintedHeight
            readonly property int status: animReady ? Image.Ready
                                          : (animSourceText !== "" && animPhoto.status === Image.Loading) ? Image.Loading
                                          : stillPhoto.status
            scale: root.zoom
            rotation: root.angle
            Behavior on scale { NumberAnimation { duration: 120; easing.type: Easing.OutCubic } }
            Behavior on rotation { NumberAnimation { duration: 160; easing.type: Easing.OutCubic } }

            Image {
                id: stillPhoto
                objectName: "viewerStillPhoto"
                anchors.fill: parent
                autoTransform: true
                visible: !photo.animReady
                source: root.screenshotMode ? ZaloClient.screenshot.previewUrl
                        : (!root.isVideo && !root.reloading ? MediaSource.toSource(root.currentUrl) : "")
                asynchronous: true
                cache: false
                fillMode: Image.PreserveAspectFit
                smooth: true
                mipmap: true
                sourceSize.width: root.screenshotMode ? 2048 : (root.fullResDecode ? 0 : root.decodeSide)
                sourceSize.height: root.screenshotMode ? 2048 : (root.fullResDecode ? 0 : root.decodeSide)
            }

            AnimatedImage {
                id: animPhoto
                anchors.fill: parent
                source: (!root.isVideo && !root.reloading && root.isAnimated && root.currentUrl !== "") ? root.currentUrl : ""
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
                onExportFinished: function(action: string, filePath: string, destinationUrl: string, ok: bool): void {
                    if (action === "copy") {
                        if (ok) ZaloClient.mediaSaver.copyImage("file://" + filePath);
                        else ZaloClient.showNotice(I18n.t("Không sao chép được ảnh.", "Couldn't copy the picture."));
                    } else if (action === "print") {
                        if (ok) ZaloClient.printMedia("file://" + filePath);
                        else ZaloClient.showNotice(I18n.t("Không tải được hình ảnh để in.", "Couldn't load picture for printing."));
                    } else if (action === "save") {
                        if (ok) ZaloClient.mediaSaver.savePhoto("file://" + filePath, destinationUrl);
                        else ZaloClient.mediaSaver.savePhoto(root.currentUrl, destinationUrl);
                    } else if (action === "compose") {
                        if (ok) {
                            ImageViewerState.drawingReady(filePath);
                            ImageViewerState.close();
                        } else {
                            ZaloClient.showNotice(I18n.t("Không lưu được hình vẽ. Hãy thử lại.", "Couldn't save the drawing. Try again."));
                        }
                    }
                }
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
                onClicked: root.toggleVideoPlayback()

                Rectangle {
                    visible: !root.videoPlaying && !root.videoFailed
                    anchors.centerIn: videoTap
                    width: Theme.dp(64)
                    height: Theme.dp(64)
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
                if (Math.abs(swipeDrag.travel) > Theme.dp(80)) root.go(swipeDrag.travel < 0 ? 1 : -1);
                swipeDrag.travel = 0;
            }
        }

        ZBusyIndicator {
            anchors.centerIn: parent
            visible: (!root.isVideo && photo.status === Image.Loading) || (root.isVideo && root.videoLoading)
            running: visible && (Window.window ? (Window.window.visible && Window.window.visibility !== Window.Minimized) : true)
        }
        Loader {
            anchors.centerIn: parent
            active: (!root.isVideo && photo.status === Image.Error) || (root.isVideo && root.videoFailed)
            sourceComponent: ColumnLayout {
                spacing: 10
                ZText {
                    Layout.alignment: Qt.AlignHCenter
                    text: root.isVideo ? (ZaloClient.multimediaAvailable
                                          ? I18n.t("Không phát được video trực tiếp trong ứng dụng", "Couldn't play the video in-app")
                                          : I18n.t("Máy này chưa phát được video", "Video playback isn't available on this computer"))
                                       : I18n.t("Không tải được ảnh", "Couldn't load the picture")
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
                width: Theme.dp(44)
                height: Theme.dp(44)
                anchors.verticalCenter: stage.verticalCenter
                x: navBtn.atLeft ? 0 : stage.width - width
                iconName: navBtn.icon
                iconSize: 24
                color: "#24FFFFFF"
                hoverColor: "#47FFFFFF"
                onClicked: root.go(navBtn.step)
            }
        }
    }

    Loader {
        id: videoControls
        active: root.isVideo
        visible: active
        anchors.bottom: strip.visible ? strip.top : root.bottom
        anchors.bottomMargin: strip.visible ? Theme.dp(8) : Theme.dp(16)
        anchors.horizontalCenter: root.horizontalCenter
        width: Math.min(root.width - Theme.dp(48), Theme.dp(640))
        height: Theme.dp(44)
        sourceComponent: Rectangle {
            id: videoBar
            radius: height / 2
            color: "#A6000000"
            MouseArea { anchors.fill: videoBar }

            RowLayout {
                anchors.fill: videoBar
                anchors.leftMargin: Theme.dp(12)
                anchors.rightMargin: Theme.dp(14)
                spacing: Theme.dp(10)

                ZIconButton {
                    overlayStyle: true
                    iconName: root.videoPlaying ? "pause" : "play"
                    onClicked: root.toggleVideoPlayback()
                }

                ZText {
                    text: TextUtils.clockText(root.videoPosition / 1000) + " / " + TextUtils.clockText(root.videoDuration / 1000)
                    color: "#E5E7EB"
                    font.pixelSize: Theme.fontSmall
                }

                ZSlider {
                    id: seekSlider
                    Layout.fillWidth: true
                    from: 0
                    to: Math.max(1, root.videoDuration)
                    value: pressed ? value : root.videoPosition
                    onMoved: {
                        if (root.videoSeekable) root.videoPlayer.position = value;
                    }
                    background: Rectangle {
                        id: seekTrack
                        x: seekSlider.leftPadding
                        y: seekSlider.topPadding + seekSlider.availableHeight / 2 - height / 2
                        implicitWidth: Theme.dp(200)
                        implicitHeight: Theme.dp(4)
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
                        implicitWidth: Theme.dp(12)
                        implicitHeight: Theme.dp(12)
                        radius: width / 2
                        color: "#FFFFFF"
                    }
                }

                ZIconButton {
                    overlayStyle: true
                    iconName: root.videoMuted ? "volume_off" : "volume"
                    onClicked: {
                        if (root.videoPlayer) {
                            root.videoPlayer.muted = !root.videoPlayer.muted;
                        }
                    }
                }
            }
        }
    }

    Rectangle {
        id: topBar
        anchors.top: root.top
        anchors.left: root.left
        anchors.right: root.right
        height: Theme.dp(56)
        color: "#59000000"
        MouseArea { anchors.fill: parent }

        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: Theme.dp(20)
            anchors.rightMargin: Theme.dp(12)
            spacing: Theme.dp(6)

            ColumnLayout {
                spacing: 0
                Layout.fillWidth: true
                Layout.minimumWidth: Theme.dp(60)
                ZText {
                    text: root.screenshotMode ? I18n.t("Xem trước ảnh chụp", "Screenshot preview")
                                              : (ImageViewerState.currentIsMine ? I18n.t("Bạn", "You") : ImageViewerState.currentSenderName)
                    color: "#FFFFFF"
                    font.pixelSize: Theme.fontBodyLarge
                    font.weight: Font.DemiBold
                    elide: Text.ElideRight
                    Layout.fillWidth: true
                }
                ZText {
                    text: root.screenshotMode
                        ? (ZaloClient.screenshot.imageWidth > 0 && ZaloClient.screenshot.imageHeight > 0
                           ? ZaloClient.screenshot.imageWidth + " × " + ZaloClient.screenshot.imageHeight
                             + (ZaloClient.screenshot.aspectRatioLabel !== "" ? " · " + ZaloClient.screenshot.aspectRatioLabel : "")
                           : "")
                        : TextUtils.formatLocalTime(ImageViewerState.currentTs, "HH:mm dd/MM/yyyy")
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
                Layout.rightMargin: Theme.dp(12)
            }

            component ToolButtonIcon: ZIconButton {
                id: tb
                property bool active: false
                width: Theme.dp(36)
                height: Theme.dp(36)
                Layout.preferredWidth: Theme.dp(36)
                Layout.preferredHeight: Theme.dp(36)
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
                id: toolsFlick
                objectName: "imageViewerToolsFlick"
                visible: !root.multiSelect
                Layout.fillWidth: true
                Layout.preferredWidth: toolsStrip.implicitWidth
                Layout.minimumWidth: 0
                Layout.preferredHeight: Theme.dp(36)
                Layout.maximumWidth: toolsStrip.implicitWidth
                clip: true
                contentWidth: toolsStrip.implicitWidth
                contentHeight: Theme.dp(36)
                flickableDirection: Flickable.HorizontalFlick
                boundsBehavior: Flickable.StopAtBounds
                interactive: contentWidth > width

                Row {
                    id: toolsStrip
                    objectName: "imageViewerToolsStrip"
                    height: Theme.dp(36)
                    spacing: Theme.dp(4)

                    ToolButtonIcon { visible: !root.isVideo; iconName: "zoom_out"; tooltip: I18n.t("Thu nhỏ (− hoặc Ctrl+cuộn chuột)", "Zoom out (− or Ctrl+scroll)"); onClicked: ImageViewerState.zoomBy(0.8) }
                    ToolButtonLabel { visible: !root.isVideo; text: Math.round(root.zoom * 100) + "%"; tip: I18n.t("Vừa khung (0)", "Fit (0)"); onClicked: ImageViewerState.fitView() }
                    ToolButtonIcon { visible: !root.isVideo; iconName: "zoom_in"; tooltip: I18n.t("Phóng to (+ hoặc Ctrl+cuộn chuột)", "Zoom in (+ or Ctrl+scroll)"); onClicked: ImageViewerState.zoomBy(1.25) }
                    ToolButtonIcon { visible: !root.isVideo && !root.screenshotMode; iconName: "rotate"; tooltip: I18n.t("Xoay (R)", "Rotate (R)"); onClicked: ImageViewerState.rotate(90) }
                    ToolButtonIcon {
                        visible: !root.isVideo
                        iconName: "edit"
                        active: root.annotating
                        tooltip: root.annotating ? I18n.t("Ẩn thanh công cụ vẽ", "Hide drawing tools") : I18n.t("Vẽ & Ghi chú", "Annotate")
                        onClicked: root.showDrawTools(!root.annotating)
                    }
                    ToolButtonIcon {
                        objectName: "screenshotCopyButton"
                        visible: !root.isVideo
                        iconName: "copy"
                        tooltip: root.screenshotMode
                            ? I18n.t("Sao chép ảnh chụp (" + root.copyShortcut + ")", "Copy screenshot (" + root.copyShortcut + ")")
                            : (root.strokeCount > 0 ? I18n.t("Sao chép ảnh kèm ghi chú (" + root.copyShortcut + ")", "Copy picture with notes (" + root.copyShortcut + ")") : I18n.t("Sao chép ảnh (" + root.copyShortcut + ")", "Copy picture (" + root.copyShortcut + ")"))
                        onClicked: root.copyCurrentImage()
                    }
                    ToolButtonIcon {
                        visible: !root.isVideo && !root.screenshotMode
                        iconName: "print"
                        tooltip: I18n.t("In ảnh (Ctrl+P)", "Print picture (Ctrl+P)")
                        onClicked: root.printCurrentImage()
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
                        onClicked: root.finishComposing()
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
                active: root.multiSelect
                visible: active
                Layout.fillWidth: true
                Layout.minimumWidth: 0
                Layout.preferredHeight: Theme.dp(36)
                Layout.maximumWidth: multiLoader.implicitWidth
                sourceComponent: Flickable {
                    objectName: "imageViewerMultiFlick"
                    implicitWidth: multiTools.implicitWidth
                    clip: true
                    contentWidth: multiTools.implicitWidth
                    contentHeight: Theme.dp(36)
                    flickableDirection: Flickable.HorizontalFlick
                    boundsBehavior: Flickable.StopAtBounds
                    interactive: contentWidth > width

                    Row {
                        id: multiTools
                        height: Theme.dp(36)
                        spacing: Theme.dp(4)

                        ZText {
                            width: implicitWidth
                            height: Theme.dp(36)
                            verticalAlignment: Text.AlignVCenter
                            text: I18n.t("Đã chọn " + ImageViewerState.selectedCount, "Selected " + ImageViewerState.selectedCount)
                            color: "#FFFFFF"
                            leftPadding: Theme.dp(6)
                            rightPadding: Theme.dp(6)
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
                            onClicked: root.downloadSelected()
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
                onClicked: root.closeViewer()
            }
        }
    }

    ImageViewerThumbStrip {
        id: strip
        visible: root.count > 1
        anchors.bottom: root.bottom
        anchors.bottomMargin: Theme.dp(12)
        anchors.horizontalCenter: root.horizontalCenter
        width: Math.min(root.width - Theme.dp(48), root.count * Theme.dp(64))
        onThumbClicked: function(index: int, modifiers: int): void {
            root.thumbClicked(index, modifiers);
        }
    }

    ZFilePicker {
        id: saveDialog
        title: root.screenshotMode ? I18n.t("Lưu ảnh chụp màn hình", "Save screenshot")
                                   : (root.isVideo ? I18n.t("Lưu video", "Save video") : I18n.t("Lưu ảnh", "Save picture"))
        fileMode: ZFilePicker.SaveFile
        nameFilters: root.screenshotMode
            ? [I18n.t("Ảnh PNG (*.png)", "PNG image (*.png)"),
               I18n.t("Ảnh JPEG (*.jpg *.jpeg)", "JPEG image (*.jpg *.jpeg)"),
               I18n.t("Tất cả tệp (*)", "All files (*)")]
            : (root.isVideo
               ? [I18n.t("Video (*.mp4 *.mov *.webm *.mkv *.m4v *.avi)", "Videos (*.mp4 *.mov *.webm *.mkv *.m4v *.avi)"),
                  I18n.t("Tất cả tệp (*)", "All files (*)")]
               : [I18n.t("Hình ảnh (*.jpg *.jpeg *.png *.webp *.gif)", "Images (*.jpg *.jpeg *.png *.webp *.gif)"),
                  I18n.t("Tất cả tệp (*)", "All files (*)")])
        onAccepted: {
            if (root.screenshotMode) {
                ZaloClient.screenshot.saveToUrl(saveDialog.selectedFile);
                return;
            }
            const destUrl = TextUtils.urlText(saveDialog.selectedFile);
            if (root.strokeCount > 0 && !root.isVideo) {
                root.pendingSaveDest = destUrl;
                const tempPath = ZaloClient.mediaSaver.annotatedImagePath();
                annotationCanvas.exportAnnotatedImage("save", root.currentUrl, tempPath, root.pendingSaveDest, root.angle);
            } else if (!root.isVideo) {
                ZaloClient.mediaSaver.savePhoto(root.currentUrl, destUrl);
            } else {
                ZaloClient.mediaSaver.saveMedia(root.currentUrl, destUrl);
            }
        }
    }

    Loader {
        id: annotationBarLoader
        anchors.top: topBar.bottom
        anchors.topMargin: Theme.dp(10)
        anchors.horizontalCenter: root.horizontalCenter
        z: 10
        active: root.annotating && !root.isVideo
        visible: active
        sourceComponent: ImageViewerAnnotateBar {
            maxBarWidth: root.width - Theme.dp(24)
            currentTool: annotationCanvas.tool
            drawHex: annotationCanvas.strokeColor
            strokeCount: root.strokeCount
            undoShortcut: root.undoShortcut
            screenshotMode: root.screenshotMode
            styledFrame: ZaloClient.screenshot.styledFrame
            canUndo: ZaloClient.screenshot.canUndo
            canReset: ZaloClient.screenshot.canReset
            onToolSelected: function(tool: string): void {
                annotationCanvas.tool = root.screenshotMode && annotationCanvas.tool === tool ? "none" : tool;
            }
            onColorSelected: function(hex: string): void {
                annotationCanvas.strokeColor = hex;
            }
            onUndoRequested: annotationCanvas.undo()
            onClearRequested: annotationCanvas.clearStrokes()
            onStyledFrameToggled: ZaloClient.screenshot.styledFrame = !ZaloClient.screenshot.styledFrame
            onResetRequested: {
                annotationCanvas.tool = "none";
                ZaloClient.screenshot.resetEdits();
            }
            onDoneRequested: root.showDrawTools(false)
        }
    }

    Rectangle {
        objectName: "screenshotModeHint"
        visible: root.screenshotMode && annotationCanvas.drawing
        anchors.bottom: root.bottom
        anchors.bottomMargin: Theme.dp(12)
        anchors.horizontalCenter: root.horizontalCenter
        z: 10
        radius: height / 2
        color: "#CC141414"
        border.color: "#26FFFFFF"
        border.width: 1
        implicitWidth: Math.min(root.width - Theme.dp(32), hintText.implicitWidth + Theme.dp(24))
        implicitHeight: Theme.dp(28)

        ZText {
            id: hintText
            anchors.centerIn: parent
            width: Math.min(implicitWidth, root.width - Theme.dp(56))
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

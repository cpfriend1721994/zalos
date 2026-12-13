pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Window
import QtMultimedia
import Zalos

Rectangle {
    id: root
    readonly property bool windowShowing: UiWindow.showing
    objectName: "imageViewerRoot"
    color: "#EB000000"
    focus: true

    readonly property int count: ImageViewerState.count
    readonly property bool multiSelect: ImageViewerState.selectedCount > 0
    readonly property string currentUrl: ImageViewerState.currentUrl
    readonly property bool isVideo: ImageViewerState.currentIsVideo
    readonly property bool isAnimated: ImageViewerState.currentIsAnimated
    property real zoom: 1.0
    property double lastZoomToggleAt: 0
    property bool fullResDecode: false
    readonly property int decodeSide: Math.max(512, Math.ceil(Math.max(stage.width, stage.height) * Screen.devicePixelRatio))
    property real angle: 0
    readonly property real minZoom: 0.25
    readonly property real maxZoom: 8.0
    property bool annotating: false
    property string currentDrawTool: "pen"
    property string drawHex: "#FF3B30"
    readonly property AnnotationStrokes strokes: AnnotationStrokes {}
    readonly property int strokeCount: root.strokes.count
    property AnnotationStroke currentStroke: null

    property string pendingSaveUrl: ""
    readonly property string copyShortcut: ZaloClient.shortcuts.primaryText("edit.copy")
    readonly property string undoShortcut: ZaloClient.shortcuts.primaryText("edit.undo")
    function grabForCopy(result: var): void {
        const tempPath = ZaloClient.annotatedImageTempPath()
        if (result.saveToFile(tempPath)) ZaloClient.copyImage("file://" + tempPath)
    }
    function grabForPrint(result: var): void {
        const tempPath = ZaloClient.annotatedImageTempPath()
        if (result.saveToFile(tempPath)) ZaloClient.printMedia("file://" + tempPath)
    }
    function grabForSave(result: var): void {
        const tempPath = ZaloClient.annotatedImageTempPath()
        if (result.saveToFile(tempPath)) ZaloClient.saveMediaTo("file://" + tempPath, root.pendingSaveUrl)
        else ZaloClient.saveMediaTo(root.currentUrl, root.pendingSaveUrl)
    }
    function copyCurrentImage(): void {
        if (root.strokeCount > 0 && !root.isVideo) {
            photo.grabToImage(root.grabForCopy)
        } else {
            ZaloClient.copyImage(root.currentUrl)
        }
    }
    function printCurrentImage(): void {
        if (root.strokeCount > 0 && !root.isVideo) {
            photo.grabToImage(root.grabForPrint)
        } else {
            ZaloClient.printMedia(root.currentUrl)
        }
    }
    function grabForCompose(result: var): void {
        const tempPath = ZaloClient.doodleTempPath()
        if (result.saveToFile(tempPath)) {
            ImageViewerState.drawingReady(tempPath)
            ImageViewerState.close()
        } else {
            ZaloClient.showNotice(I18n.t("Không lưu được hình vẽ. Hãy thử lại.", "Couldn't save the drawing. Try again."))
        }
    }
    function finishComposing(): void {
        if (root.strokeCount === 0) {
            ZaloClient.showNotice(I18n.t("Hãy vẽ gì đó trước khi thêm vào tin nhắn.", "Draw something before adding it to the message."))
            return
        }
        photo.grabToImage(root.grabForCompose)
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
        target: ZaloClient
        function onDrawingBackgroundReady(url: string): void {
            root.backgroundPopupOpen = false;
            ImageViewerState.setComposingBackground(url);
        }
    }
    Connections {
        target: ImageViewerState
        function onComposingChanged(): void {
            if (ImageViewerState.composing) root.annotating = true;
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
        for (let i = 0; i < ImageViewerState.selectedCount; ++i) {
            const entry = ImageViewerState.entries.at(ImageViewerState.selectedIndexes[i]) as ImageViewerEntry;
            if (entry && entry.url !== "") ZaloClient.downloadFileMessage(entry.url, "");
        }
    }
    property MediaPlayer videoPlayer: null
    property bool videoFetching: false
    property bool videoFetchError: false
    readonly property bool videoPlaying: !!videoPlayer && videoPlayer.playbackState === MediaPlayer.PlayingState
    readonly property bool videoLoading: root.videoFetching || (!!videoPlayer && (videoPlayer.mediaStatus === MediaPlayer.LoadingMedia
                                                           || videoPlayer.mediaStatus === MediaPlayer.BufferingMedia))
    readonly property bool videoFailed: (root.isVideo && !ZaloClient.multimediaAvailable)
                                        || root.videoFetchError
                                        || (!!videoPlayer && videoPlayer.error !== MediaPlayer.NoError)
    readonly property bool videoMuted: !videoPlayer || (videoPlayer.audioOutput as AudioOutput).muted
    readonly property real videoPosition: videoPlayer ? videoPlayer.position : 0
    readonly property real videoDuration: videoPlayer ? videoPlayer.duration : 0
    readonly property bool videoSeekable: !!videoPlayer && videoPlayer.seekable

    function requestCanvasRepaint(): void {
        if (drawCanvas.visible) {
            drawCanvas.requestPaint();
        }
    }

    function fitView(): void {
        zoom = 1.0;
        angle = 0;
        photo.x = 0;
        photo.y = 0;
    }
    function resetView(): void {
        fitView();
        strokes.clear();
        annotating = false;
        requestCanvasRepaint();
    }
    function go(delta: int): void {
        if (count < 2) return;
        stopVideo();
        ImageViewerState.index = (ImageViewerState.index + delta + count) % count;
        resetView();
    }
    function setZoom(value: real): void {
        if (root.isVideo) return;
        zoom = Math.max(minZoom, Math.min(maxZoom, value));
        if (zoom > 1.0) root.fullResDecode = true;
        if (zoom <= 1.0) { photo.x = 0; photo.y = 0; }
    }
    function zoomBy(factor: real): void {
        root.setZoom(root.zoom * factor);
    }
    function toggleZoom(): void {
        const now = TextUtils.nowMs();
        if (now - root.lastZoomToggleAt < 350) return;
        root.lastZoomToggleAt = now;
        if (root.zoom > 1.0) root.fitView();
        else root.zoomBy(2.0);
    }
    function timeText(ts: real): string {
        if (!ts) return "";
        return TextUtils.formatLocalTime(ts, "HH:mm dd/MM/yyyy");
    }
    function formatDuration(ms: real): string {
        if (!ms || ms < 0) return "00:00";
        const totalSec = Math.floor(ms / 1000);
        const m = Math.floor(totalSec / 60);
        const s = totalSec % 60;
        return (m < 10 ? "0" : "") + m + ":" + (s < 10 ? "0" : "") + s;
    }
    function toggleVideoPlayback(): void {
        if (!root.isVideo || !videoPlayer) return;
        if (videoPlayer.playbackState === MediaPlayer.PlayingState) videoPlayer.pause();
        else videoPlayer.play();
    }
    function retryCurrentMedia(): void {
        if (root.currentUrl.length === 0) return;
        if (root.isVideo) {
            root.releaseVideo();
            root.loadVideo(root.currentUrl);
            return;
        }
        stillPhoto.source = "";
        stillPhoto.source = MediaSource.toSource(root.currentUrl);
        if (root.isAnimated) {
            animPhoto.source = "";
            animPhoto.source = root.currentUrl;
        }
    }
    function stopVideo(): void { if (videoPlayer) videoPlayer.stop(); }
    function releaseVideo(): void {
        videoFetching = false;
        videoFetchError = false;
        if (!videoPlayer) return;
        videoPlayer.stop();
        videoPlayer.source = "";
    }
    function loadVideo(sourceUrl: string): void {
        if (!ZaloClient.multimediaAvailable) return;
        videoFetchError = false;
        const lower = TextUtils.fold(sourceUrl);
        if (TextUtils.startsWith(lower, "http://") || TextUtils.startsWith(lower, "https://")) {
            videoFetching = true;
            ZaloClient.prepareVideoPlayback(sourceUrl);
            return;
        }
        videoFetching = false;
        if (!videoPlayer) videoPlayer = videoPlayerComponent.createObject(root) as MediaPlayer;
        if (!videoPlayer) return;
        videoPlayer.source = sourceUrl;
        videoPlayer.play();
    }

    onCurrentUrlChanged: {
        root.stopVideo();
        root.fullResDecode = false;
        if (root.isVideo && root.currentUrl.length > 0) {
            root.loadVideo(root.currentUrl);
        } else if (videoPlayer) {
            releaseVideo();
            videoPlayer.destroy();
            videoPlayer = null;
        }
    }

    Component.onCompleted: {
        forceActiveFocus();
        if (root.isVideo && root.currentUrl) loadVideo(root.currentUrl);
    }
    Component.onDestruction: releaseVideo()
    Keys.onEscapePressed: { root.stopVideo(); ImageViewerState.close(); }
    Keys.onLeftPressed: go(-1)
    Keys.onRightPressed: go(1)
    Keys.onPressed: function(event) {
        if (event.key === Qt.Key_Space && root.isVideo) { root.toggleVideoPlayback(); event.accepted = true; }
        else if (event.key === Qt.Key_Plus || event.key === Qt.Key_Equal) { zoomBy(1.25); event.accepted = true; }
        else if (event.key === Qt.Key_Minus) { zoomBy(0.8); event.accepted = true; }
        else if (event.key === Qt.Key_0) { fitView(); event.accepted = true; }
        else if (event.key === Qt.Key_R && !root.isVideo) { angle += (event.modifiers & Qt.ShiftModifier) ? -90 : 90; event.accepted = true; }
        else if ((event.modifiers & Qt.ControlModifier) && event.key === Qt.Key_C && !root.isVideo) { root.copyCurrentImage(); event.accepted = true; }
        else if ((event.modifiers & Qt.ControlModifier) && event.key === Qt.Key_P && !root.isVideo) { root.printCurrentImage(); event.accepted = true; }
        else if ((event.modifiers & Qt.ControlModifier) && event.key === Qt.Key_S) { saveDialog.open(); event.accepted = true; }
        else if ((event.modifiers & Qt.ControlModifier) && event.key === Qt.Key_Z && root.annotating) {
            if (root.strokeCount > 0) {
                root.strokes.removeLast();
                root.requestCanvasRepaint();
            }
            event.accepted = true;
        }
    }

    Component {
        id: videoPlayerComponent
        MediaPlayer {
            audioOutput: AudioOutput { muted: false }
            videoOutput: videoOut.item ? (videoOut.item as ZVideoView).output : null
        }
    }

    Connections {
        target: ZaloClient
        function onVideoPlaybackReady(originalUrl: string, localFileUrl: string, error: string): void {
            if (!root.isVideo || originalUrl !== root.currentUrl) return;
            root.videoFetching = false;
            if (error.length > 0 || localFileUrl.length === 0) {
                root.videoFetchError = true;
                return;
            }
            root.videoFetchError = false;
            if (!root.videoPlayer) root.videoPlayer = videoPlayerComponent.createObject(root) as MediaPlayer;
            if (!root.videoPlayer) return;
            root.videoPlayer.source = localFileUrl;
            root.videoPlayer.play();
        }
    }

    MouseArea {
        anchors.fill: parent
        onClicked: { root.stopVideo(); ImageViewerState.close(); }
    }

    Item {
        id: stage
        anchors.top: topBar.bottom
        anchors.bottom: videoControls.visible ? videoControls.top : (strip.visible ? strip.top : parent.bottom)
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.margins: 16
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
                anchors.fill: parent
                visible: !photo.animReady
                source: !root.isVideo ? MediaSource.toSource(root.currentUrl) : ""
                asynchronous: true
                cache: false
                fillMode: Image.PreserveAspectFit
                smooth: true
                mipmap: true
                sourceSize.width: root.fullResDecode ? 0 : root.decodeSide
                sourceSize.height: root.fullResDecode ? 0 : root.decodeSide
            }

            AnimatedImage {
                id: animPhoto
                anchors.fill: parent
                source: (!root.isVideo && root.isAnimated && root.currentUrl.length > 0) ? root.currentUrl : ""
                cache: false
                smooth: true
                fillMode: Image.PreserveAspectFit
                playing: status === Image.Ready && root.visible && !root.annotating && root.windowShowing
                visible: status === Image.Ready
            }

            MouseArea {
                anchors.centerIn: parent
                width: photo.paintedWidth
                height: photo.paintedHeight
                acceptedButtons: Qt.LeftButton
                enabled: !root.annotating
                cursorShape: root.zoom > 1.0 ? (dragHandler.active ? Qt.ClosedHandCursor : Qt.OpenHandCursor) : Qt.ArrowCursor
                onDoubleClicked: root.toggleZoom()
            }
            DragHandler {
                id: dragHandler
                enabled: !root.isVideo && root.zoom > 1.0 && !root.annotating
                target: photo
            }

            Canvas {
                id: drawCanvas
                anchors.centerIn: parent
                width: photo.paintedWidth
                height: photo.paintedHeight
                visible: root.annotating && !root.isVideo && photo.status === Image.Ready
                z: 2
                onPaint: {
                        var ctx = getContext("2d")
                        ctx.clearRect(0, 0, width, height)
                        for (var i = 0; i < root.strokeCount; i++) {
                            var s = root.strokes.at(i) as AnnotationStroke
                            ctx.strokeStyle = s.color
                            ctx.fillStyle = s.color
                            ctx.lineWidth = 3
                            ctx.lineCap = "round"
                            ctx.lineJoin = "round"
                            if (s.type === "pen" && s.pointCount > 1) {
                                ctx.beginPath()
                                ctx.moveTo(s.pointX(0), s.pointY(0))
                                for (var j = 1; j < s.pointCount; j++) ctx.lineTo(s.pointX(j), s.pointY(j))
                                ctx.stroke()
                            } else if (s.type === "rect") {
                                ctx.strokeRect(s.x, s.y, s.w, s.h)
                            } else if (s.type === "arrow") {
                                ctx.beginPath()
                                ctx.moveTo(s.x1, s.y1)
                                ctx.lineTo(s.x2, s.y2)
                                ctx.stroke()
                                var angle = Math.atan2(s.y2 - s.y1, s.x2 - s.x1)
                                ctx.beginPath()
                                ctx.moveTo(s.x2, s.y2)
                                ctx.lineTo(s.x2 - 14 * Math.cos(angle - Math.PI / 6), s.y2 - 14 * Math.sin(angle - Math.PI / 6))
                                ctx.lineTo(s.x2 - 14 * Math.cos(angle + Math.PI / 6), s.y2 - 14 * Math.sin(angle + Math.PI / 6))
                                ctx.closePath()
                                ctx.fill()
                            } else if (s.type === "text") {
                                ctx.font = "bold 16px sans-serif"
                                ctx.fillText(s.text, s.x, s.y)
                            }
                        }
                        if (root.currentStroke) {
                            var cs = root.currentStroke
                            ctx.strokeStyle = cs.color
                            ctx.fillStyle = cs.color
                            ctx.lineWidth = 3
                            ctx.lineCap = "round"
                            ctx.lineJoin = "round"
                            if (cs.type === "pen" && cs.pointCount > 1) {
                                ctx.beginPath()
                                ctx.moveTo(cs.pointX(0), cs.pointY(0))
                                for (var k = 1; k < cs.pointCount; k++) ctx.lineTo(cs.pointX(k), cs.pointY(k))
                                ctx.stroke()
                            } else if (cs.type === "rect") {
                                ctx.strokeRect(cs.x, cs.y, cs.w, cs.h)
                            } else if (cs.type === "arrow") {
                                ctx.beginPath()
                                ctx.moveTo(cs.x1, cs.y1)
                                ctx.lineTo(cs.x2, cs.y2)
                                ctx.stroke()
                            }
                        }
                    }

                    MouseArea {
                        id: drawMouse
                        anchors.fill: parent
                        enabled: root.annotating && !root.isVideo
                        cursorShape: Qt.CrossCursor
                        preventStealing: true
                        onPressed: function(mouse) {
                            if (root.currentDrawTool === "pen") {
                                root.currentStroke = root.strokes.startStroke("pen", root.drawHex, mouse.x, mouse.y)
                            } else if (root.currentDrawTool === "rect") {
                                root.currentStroke = root.strokes.startStroke("rect", root.drawHex, mouse.x, mouse.y)
                            } else if (root.currentDrawTool === "arrow") {
                                root.currentStroke = root.strokes.startStroke("arrow", root.drawHex, mouse.x, mouse.y)
                            } else if (root.currentDrawTool === "text") {
                                textInputDialog.targetX = mouse.x;
                                textInputDialog.targetY = mouse.y;
                                textInputDialog.open();
                            }
                        }
                        onPositionChanged: function(mouse) {
                            if (!root.currentStroke) return
                            if (root.currentDrawTool === "pen") {
                                root.currentStroke.addPoint(mouse.x, mouse.y)
                            } else if (root.currentDrawTool === "rect") {
                                root.currentStroke.dragRect(mouse.x, mouse.y)
                            } else if (root.currentDrawTool === "arrow") {
                                root.currentStroke.dragArrow(mouse.x, mouse.y)
                            }
                            drawCanvas.requestPaint()
                        }
                        onReleased: function(mouse) {
                            if (root.currentStroke) {
                                root.strokes.append(root.currentStroke)
                                root.currentStroke = null
                                drawCanvas.requestPaint()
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

        Item {
            visible: root.isVideo && ZaloClient.multimediaAvailable
            anchors.fill: videoOut

            MouseArea {
                anchors.fill: parent
                cursorShape: Qt.PointingHandCursor
                onClicked: root.toggleVideoPlayback()
            }

            Rectangle {
                visible: root.isVideo && !root.videoPlaying && !root.videoFailed
                anchors.centerIn: parent
                width: Theme.dp(64)
                height: Theme.dp(64)
                radius: width / 2
                color: "#99000000"
                ZIcon { anchors.centerIn: parent; name: "play"; size: 32; color: "#FFFFFF" }
            }
        }

        WheelHandler {
            enabled: !root.isVideo
            target: null
            onWheel: function(event) { root.zoomBy(event.angleDelta.y > 0 ? 1.15 : 1 / 1.15); }
        }

        PinchHandler {
            id: zoomPinch
            acceptedDevices: PointerDevice.TouchScreen
            enabled: !root.isVideo && !root.annotating
            target: null
            property real startZoom: 1.0
            onActiveChanged: {
                if (zoomPinch.active) zoomPinch.startZoom = root.zoom;
            }
            onScaleChanged: {
                if (zoomPinch.active) root.setZoom(zoomPinch.startZoom * zoomPinch.scale);
            }
        }

        TapHandler {
            acceptedDevices: PointerDevice.TouchScreen
            enabled: !root.isVideo && !root.annotating
            onDoubleTapped: root.toggleZoom()
        }

        DragHandler {
            id: swipeDrag
            acceptedDevices: PointerDevice.TouchScreen
            enabled: !root.isVideo && !root.annotating && root.zoom <= 1.0 && root.count > 1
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
        ColumnLayout {
            anchors.centerIn: parent
            visible: (!root.isVideo && photo.status === Image.Error) || (root.isVideo && root.videoFailed)
            spacing: 10
            Text {
                textFormat: Text.PlainText
                Layout.alignment: Qt.AlignHCenter
                text: root.isVideo ? (ZaloClient.multimediaAvailable
                                      ? I18n.t("Không phát được video trực tiếp trong ứng dụng", "Couldn't play the video in-app")
                                      : I18n.t("Máy này chưa phát được video", "Video playback isn't available on this computer"))
                                   : I18n.t("Không tải được ảnh", "Couldn't load the picture")
                color: "#CFD3D8"
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontBodyLarge
            }
            ZButton {
                objectName: "imageViewerRetryButton"
                visible: (!root.isVideo || ZaloClient.multimediaAvailable) && root.currentUrl.length > 0
                variant: "primary"
                Layout.alignment: Qt.AlignHCenter
                text: I18n.t("Thử lại", "Retry")
                onClicked: root.retryCurrentMedia()
            }
        }

        ListModel {
            id: navStepModel
            ListElement { step: -1; icon: "chevron_left"; atLeft: true }
            ListElement { step: 1; icon: "chevron_right"; atLeft: false }
        }
        Repeater {
            model: navStepModel
            Rectangle {
                id: navBtn
                required property int step
                required property string icon
                required property bool atLeft
                visible: root.count > 1
                width: Theme.dp(44)
                height: Theme.dp(44)
                radius: width / 2
                anchors.verticalCenter: parent.verticalCenter
                x: navBtn.atLeft ? 0 : parent.width - width
                color: navMouse.containsMouse ? "#47FFFFFF" : "#24FFFFFF"
                ZIcon { anchors.centerIn: parent; name: navBtn.icon; size: 24; color: "#FFFFFF" }
                MouseArea {
                    id: navMouse
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: root.go(navBtn.step)
                }
            }
        }
    }

    Rectangle {
        id: videoControls
        visible: root.isVideo
        anchors.bottom: strip.visible ? strip.top : parent.bottom
        anchors.bottomMargin: strip.visible ? Theme.dp(8) : Theme.dp(16)
        anchors.horizontalCenter: parent.horizontalCenter
        width: Math.min(parent.width - Theme.dp(48), Theme.dp(640))
        height: Theme.dp(44)
        radius: height / 2
        color: "#A6000000"
        MouseArea { anchors.fill: parent }

        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: Theme.dp(12)
            anchors.rightMargin: Theme.dp(14)
            spacing: Theme.dp(10)

            Rectangle {
                Layout.preferredWidth: Theme.dp(32)
                Layout.preferredHeight: Theme.dp(32)
                radius: width / 2
                color: playBtnMouse.containsMouse ? "#2EFFFFFF" : ThemeManager.hoverClearColor
                ZIcon {
                    anchors.centerIn: parent
                    name: root.videoPlaying ? "pause" : "play"
                    size: 18
                    color: "#FFFFFF"
                }
                MouseArea {
                    id: playBtnMouse
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: root.toggleVideoPlayback()
                }
            }

            Text {
                textFormat: Text.PlainText
                text: root.formatDuration(root.videoPosition) + " / " + root.formatDuration(root.videoDuration)
                color: "#E5E7EB"
                font.family: Theme.fontFamily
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
                    x: seekSlider.leftPadding
                    y: seekSlider.topPadding + seekSlider.availableHeight / 2 - height / 2
                    implicitWidth: Theme.dp(200)
                    implicitHeight: Theme.dp(4)
                    width: seekSlider.availableWidth
                    height: implicitHeight
                    radius: height / 2
                    color: "#40FFFFFF"
                    Rectangle {
                        width: seekSlider.visualPosition * parent.width
                        height: parent.height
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

            Rectangle {
                Layout.preferredWidth: Theme.dp(32)
                Layout.preferredHeight: Theme.dp(32)
                radius: Theme.dp(16)
                color: muteBtnMouse.containsMouse ? "#2EFFFFFF" : ThemeManager.hoverClearColor
                ZIcon {
                    anchors.centerIn: parent
                    name: root.videoMuted ? "volume_off" : "volume"
                    size: 18
                    color: "#FFFFFF"
                }
                MouseArea {
                    id: muteBtnMouse
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: {
                        if (root.videoPlayer) {
                            const out = root.videoPlayer.audioOutput as AudioOutput;
                            out.muted = !out.muted;
                        }
                    }
                }
            }
        }
    }

    Rectangle {
        id: topBar
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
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
                Text {
                    textFormat: Text.PlainText
                    text: ImageViewerState.currentIsMine ? I18n.t("Bạn", "You") : ImageViewerState.currentSenderName
                    color: "#FFFFFF"
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontBodyLarge
                    font.weight: Font.DemiBold
                    elide: Text.ElideRight
                    Layout.fillWidth: true
                }
                Text {
                    textFormat: Text.PlainText
                    text: root.timeText(ImageViewerState.currentTs)
                    color: "#AEB4BC"
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontSmall
                    elide: Text.ElideRight
                    Layout.fillWidth: true
                }
            }

            Text {
                textFormat: Text.PlainText
                visible: root.count > 1
                text: (ImageViewerState.index + 1) + " / " + root.count
                color: "#CFD3D8"
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontBody
                Layout.rightMargin: Theme.dp(12)
            }

            component ToolButtonIcon: Rectangle {
                id: tb
                property string icon: ""
                property string tip: ""
                property string label: ""
                property bool active: false
                signal clicked()
                implicitHeight: Theme.dp(36)
                implicitWidth: label.length > 0 ? labelText.implicitWidth + Theme.dp(20) : Theme.dp(36)
                width: implicitWidth
                height: implicitHeight
                Layout.preferredHeight: implicitHeight
                Layout.preferredWidth: implicitWidth
                radius: height / 2
                color: active ? Theme.zaloBlue : (tbMouse.containsMouse ? "#2EFFFFFF" : ThemeManager.hoverClearColor)
                ZIcon { visible: tb.icon.length > 0; anchors.centerIn: parent; name: tb.icon; size: 20; color: "#FFFFFF" }
                Text {
                    textFormat: Text.PlainText
                    id: labelText
                    visible: tb.label.length > 0
                    anchors.centerIn: parent
                    text: tb.label
                    color: "#FFFFFF"
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontBody
                }
                MouseArea {
                    id: tbMouse
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: tb.clicked()
                    ZTip {
                        shown: tbMouse.containsMouse && tb.tip.length > 0
                        openDelay: 400
                        text: tb.tip
                    }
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

                    ToolButtonIcon { visible: !root.isVideo; icon: "zoom_out"; tip: I18n.t("Thu nhỏ (−)", "Zoom out (−)"); onClicked: root.zoomBy(0.8) }
                    ToolButtonIcon { visible: !root.isVideo; label: Math.round(root.zoom * 100) + "%"; tip: I18n.t("Vừa khung (0)", "Fit (0)"); onClicked: root.fitView() }
                    ToolButtonIcon { visible: !root.isVideo; icon: "zoom_in"; tip: I18n.t("Phóng to (+)", "Zoom in (+)"); onClicked: root.zoomBy(1.25) }
                    ToolButtonIcon { visible: !root.isVideo; icon: "rotate"; tip: I18n.t("Xoay (R)", "Rotate (R)"); onClicked: root.angle += 90 }
                    ToolButtonIcon {
                        visible: !root.isVideo
                        icon: "edit"
                        active: root.annotating
                        tip: root.annotating ? I18n.t("Ẩn thanh công cụ vẽ", "Hide drawing tools") : I18n.t("Vẽ & Ghi chú", "Annotate")
                        onClicked: root.annotating = !root.annotating
                    }
                    ToolButtonIcon {
                        visible: !root.isVideo
                        icon: "copy"
                        tip: root.strokeCount > 0 ? I18n.t("Sao chép ảnh kèm ghi chú (" + root.copyShortcut + ")", "Copy picture with notes (" + root.copyShortcut + ")") : I18n.t("Sao chép ảnh (" + root.copyShortcut + ")", "Copy picture (" + root.copyShortcut + ")")
                        onClicked: root.copyCurrentImage()
                    }
                    ToolButtonIcon {
                        visible: !root.isVideo
                        icon: "print"
                        tip: I18n.t("In ảnh (Ctrl+P)", "Print picture (Ctrl+P)")
                        onClicked: root.printCurrentImage()
                    }
                    ToolButtonIcon {
                        visible: ImageViewerState.composing
                        icon: "image"
                        tip: I18n.t("Đổi nền bản vẽ: chọn màu hoặc ảnh từ máy", "Change the drawing background: a colour or a picture from this computer")
                        onClicked: root.backgroundPopupOpen = true
                    }
                    ToolButtonIcon {
                        visible: ImageViewerState.composing
                        active: true
                        label: I18n.t("Thêm vào tin nhắn", "Add to message")
                        tip: I18n.t("Gửi bản vẽ kèm tin nhắn đang soạn", "Attach this drawing to the message you are writing")
                        onClicked: root.finishComposing()
                    }
                    ToolButtonIcon {
                        visible: root.count > 1
                        icon: "check"
                        active: ImageViewerState.selectionMode
                        tip: I18n.t("Chọn nhiều ảnh và video", "Select several pictures and videos")
                        onClicked: ImageViewerState.setSelectionMode(!ImageViewerState.selectionMode)
                    }
                    ToolButtonIcon {
                        icon: "download"
                        tip: root.isVideo ? I18n.t("Lưu video (Ctrl+S)", "Save video (Ctrl+S)")
                                          : I18n.t("Lưu ảnh (Ctrl+S)", "Save picture (Ctrl+S)")
                        onClicked: saveDialog.open()
                    }
                }
            }
            Flickable {
                id: multiFlick
                objectName: "imageViewerMultiFlick"
                visible: root.multiSelect
                Layout.fillWidth: true
                Layout.minimumWidth: 0
                Layout.preferredWidth: multiTools.implicitWidth
                Layout.preferredHeight: Theme.dp(36)
                Layout.maximumWidth: multiTools.implicitWidth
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

                    Text {
                        width: implicitWidth
                        height: Theme.dp(36)
                        verticalAlignment: Text.AlignVCenter
                        textFormat: Text.PlainText
                        text: I18n.t("Đã chọn " + ImageViewerState.selectedCount, "Selected " + ImageViewerState.selectedCount)
                        color: "#FFFFFF"
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontBody
                        leftPadding: Theme.dp(6)
                        rightPadding: Theme.dp(6)
                    }
                    ToolButtonIcon {
                        objectName: "selectAllAction"
                        label: I18n.t("Chọn tất cả", "Select all")
                        tip: I18n.t("Chọn tất cả ảnh và video", "Select all pictures and videos")
                        onClicked: ImageViewerState.selectAll()
                    }
                    ToolButtonIcon {
                        objectName: "downloadSelectedAction"
                        label: I18n.t("Tải xuống (" + ImageViewerState.selectedCount + ")", "Download (" + ImageViewerState.selectedCount + ")")
                        tip: I18n.t("Tải các mục đã chọn về máy", "Download the selected items")
                        onClicked: root.downloadSelected()
                    }
                    ToolButtonIcon {
                        objectName: "clearSelectionAction"
                        label: I18n.t("Bỏ chọn", "Clear")
                        tip: I18n.t("Bỏ chọn tất cả", "Clear the selection")
                        onClicked: ImageViewerState.clearSelection()
                    }
                    ToolButtonIcon {
                        objectName: "doneSelectionAction"
                        active: true
                        label: I18n.t("Xong", "Done")
                        tip: I18n.t("Thoát chế độ chọn", "Leave selection mode")
                        onClicked: ImageViewerState.setSelectionMode(false)
                    }
                }
            }
            ToolButtonIcon { icon: "close"; tip: I18n.t("Đóng (Esc)", "Close (Esc)"); onClicked: { root.stopVideo(); ImageViewerState.close(); } }
        }
    }

    ListView {
        id: strip
        reuseItems: true
        visible: root.count > 1
        anchors.bottom: parent.bottom
        anchors.bottomMargin: Theme.dp(12)
        anchors.horizontalCenter: parent.horizontalCenter
        width: Math.min(parent.width - Theme.dp(48), root.count * Theme.dp(64))
        height: Theme.dp(56)
        orientation: ListView.Horizontal
        spacing: Theme.dp(8)
        clip: true
        model: ImageViewerState.items
        currentIndex: ImageViewerState.index
        highlightMoveDuration: 150
        onCurrentIndexChanged: positionViewAtIndex(currentIndex, ListView.Contain)
        delegate: Rectangle {
            id: thumbTile
            required property ImageViewerEntry modelData
            required property int index
            width: Theme.dp(56)
            height: Theme.dp(56)
            radius: Theme.dp(6)
            color: "transparent"
            border.width: thumbTile.index === ImageViewerState.index ? 2 : 0
            border.color: "#FFFFFF"
            opacity: thumbTile.index === ImageViewerState.index ? 1.0 : 0.55
            Image {
                anchors.fill: parent
                anchors.margins: 2
                source: MediaSource.toSource(thumbTile.modelData.thumb !== "" ? thumbTile.modelData.thumb : thumbTile.modelData.url)
                fillMode: Image.PreserveAspectCrop
                asynchronous: true
                sourceSize.width: 112
                sourceSize.height: 112
            }
            Rectangle {
                visible: thumbTile.modelData.isVideo
                anchors.centerIn: parent
                width: Theme.dp(22)
                height: Theme.dp(22)
                radius: width / 2
                color: "#99000000"
                ZIcon { anchors.centerIn: parent; name: "play"; size: 12; color: "#FFFFFF" }
            }
            Rectangle {
                visible: ImageViewerState.isSelected(thumbTile.index)
                anchors.top: parent.top
                anchors.right: parent.right
                anchors.margins: Theme.dp(3)
                width: Theme.dp(18)
                height: Theme.dp(18)
                radius: width / 2
                color: Theme.zaloBlue
                ZIcon { anchors.centerIn: parent; name: "check"; size: 12; color: "#FFFFFF" }
            }
            MouseArea {
                anchors.fill: parent
                cursorShape: Qt.PointingHandCursor
                onClicked: mouse => root.thumbClicked(thumbTile.index, mouse.modifiers)
            }
        }
    }


    ZFilePicker {
        id: saveDialog
        title: root.isVideo ? I18n.t("Lưu video", "Save video") : I18n.t("Lưu ảnh", "Save picture")
        fileMode: ZFilePicker.SaveFile
        currentFile: ZaloClient.suggestedMediaSaveUrl(root.currentUrl)
        nameFilters: root.isVideo
            ? [I18n.t("Video (*.mp4 *.mov *.webm *.mkv)", "Videos (*.mp4 *.mov *.webm *.mkv)"),
               I18n.t("Tất cả tệp (*)", "All files (*)")]
            : [I18n.t("Hình ảnh (*.jpg *.jpeg *.png *.webp *.gif)", "Images (*.jpg *.jpeg *.png *.webp *.gif)"),
               I18n.t("Tất cả tệp (*)", "All files (*)")]
        onAccepted: {
            if (root.strokeCount > 0 && !root.isVideo) {
                root.pendingSaveUrl = TextUtils.urlText(selectedFile);
                photo.grabToImage(root.grabForSave);
            } else {
                ZaloClient.saveMediaTo(root.currentUrl, TextUtils.urlText(selectedFile))
            }
        }
    }

    Rectangle {
        id: annotationBar
        anchors.top: topBar.bottom
        anchors.topMargin: Theme.dp(12)
        anchors.horizontalCenter: parent.horizontalCenter
        z: 10
        visible: root.annotating && !root.isVideo
        height: Theme.dp(44)
        width: Math.min(parent.width - Theme.dp(24), annotateRow.implicitWidth + Theme.dp(28))
        radius: height / 2
        clip: true
        color: "#E0141414"
        border.color: "#26FFFFFF"
        border.width: 1
        MouseArea { anchors.fill: parent }

        Flickable {
            anchors.fill: parent
            anchors.leftMargin: Theme.dp(14)
            anchors.rightMargin: Theme.dp(14)
            contentWidth: annotateRow.implicitWidth
            contentHeight: height
            clip: true
            flickableDirection: Flickable.HorizontalFlick
            boundsBehavior: Flickable.StopAtBounds
            interactive: contentWidth > width

            Row {
                id: annotateRow
                objectName: "imageViewerAnnotateRow"
                anchors.verticalCenter: parent.verticalCenter
                height: Theme.dp(32)
                spacing: Theme.dp(8)

                component AnnotateToolBtn: Rectangle {
                    id: atb
                    property string tool: ""
                    property string icon: ""
                    property string tip: ""
                    y: Math.round((annotateRow.height - height) / 2)
                    width: Theme.dp(32)
                    height: Theme.dp(32)
                    radius: width / 2
                    color: root.currentDrawTool === atb.tool ? Theme.zaloBlue : (atbMouse.containsMouse ? "#26FFFFFF" : ThemeManager.hoverClearColor)
                    ZIcon { anchors.centerIn: parent; name: atb.icon; size: 18; color: "#FFFFFF" }
                    MouseArea {
                        id: atbMouse
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: root.currentDrawTool = atb.tool
                        ZTip {
                            shown: atbMouse.containsMouse && atb.tip.length > 0
                            openDelay: 300
                            text: atb.tip
                        }
                    }
                }

                AnnotateToolBtn { tool: "pen"; icon: "edit"; tip: I18n.t("Bút vẽ tự do", "Freehand pen") }
                AnnotateToolBtn { tool: "rect"; icon: "window_maximize"; tip: I18n.t("Vẽ khung chữ nhật", "Rectangle frame") }
                AnnotateToolBtn { tool: "arrow"; icon: "call_made"; tip: I18n.t("Vẽ mũi tên", "Arrow") }
                AnnotateToolBtn { tool: "text"; icon: "format_text"; tip: I18n.t("Chèn chữ", "Text note") }

                Rectangle { y: Math.round((annotateRow.height - height) / 2); width: 1; height: Theme.dp(24); color: "#33FFFFFF" }

                ListModel {
                    id: swatchModel
                    ListElement { hex: "#FF3B30" }
                    ListElement { hex: "#FFCC00" }
                    ListElement { hex: "#34C759" }
                    ListElement { hex: "#007AFF" }
                    ListElement { hex: "#FFFFFF" }
                }

                Repeater {
                    model: swatchModel
                    delegate: Rectangle {
                        id: swatchBtn
                        required property string hex
                        y: Math.round((annotateRow.height - height) / 2)
                        width: Theme.dp(22)
                        height: Theme.dp(22)
                        radius: width / 2
                        color: swatchBtn.hex
                        border.color: swatchBtn.hex === root.drawHex ? "#FFFFFF" : "#4C000000"
                        border.width: swatchBtn.hex === root.drawHex ? 2 : 1
                        scale: swatchBtn.hex === root.drawHex ? 1.15 : 1.0
                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: root.drawHex = swatchBtn.hex
                        }
                    }
                }

                Rectangle { y: Math.round((annotateRow.height - height) / 2); width: 1; height: Theme.dp(24); color: "#33FFFFFF" }

                Rectangle {
                    y: Math.round((annotateRow.height - height) / 2)
                    width: Theme.dp(32)
                    height: Theme.dp(32)
                    radius: width / 2
                    color: undoMouse.containsMouse ? "#26FFFFFF" : ThemeManager.hoverClearColor
                    ZIcon { anchors.centerIn: parent; name: "undo"; size: 18; color: root.strokeCount > 0 ? "#FFFFFF" : "#777777" }
                    MouseArea {
                        id: undoMouse
                        anchors.fill: parent
                        hoverEnabled: true
                        enabled: root.strokeCount > 0
                        cursorShape: enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
                        onClicked: {
                            root.strokes.removeLast()
                            root.requestCanvasRepaint()
                        }
                        ZTip {
                            shown: undoMouse.containsMouse
                            openDelay: 300
                            text: I18n.t("Hoàn tác (" + root.undoShortcut + ")", "Undo (" + root.undoShortcut + ")")
                        }
                    }
                }

                Rectangle {
                    y: Math.round((annotateRow.height - height) / 2)
                    width: Theme.dp(32)
                    height: Theme.dp(32)
                    radius: width / 2
                    color: clearMouse.containsMouse ? "#26FFFFFF" : ThemeManager.hoverClearColor
                    ZIcon { anchors.centerIn: parent; name: "trash"; size: 18; color: root.strokeCount > 0 ? "#FFFFFF" : "#777777" }
                    MouseArea {
                        id: clearMouse
                        anchors.fill: parent
                        hoverEnabled: true
                        enabled: root.strokeCount > 0
                        cursorShape: enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
                        onClicked: {
                            root.strokes.clear()
                            root.requestCanvasRepaint()
                        }
                        ZTip {
                            shown: clearMouse.containsMouse
                            openDelay: 300
                            text: I18n.t("Xóa toàn bộ nét vẽ", "Clear all drawings")
                        }
                    }
                }
            }
        }
    }

    ZConfirmDialog {
        id: textInputDialog
        property real targetX: 0
        property real targetY: 0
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
            const note = TextUtils.trimmed(annotationField.text);
            if (!TextUtils.isBlank(note)) {
                const posX = textInputDialog.targetX;
                const posY = textInputDialog.targetY;
                root.strokes.appendText(root.drawHex, note, posX, posY)
                root.requestCanvasRepaint()
            }
            annotationField.text = ""
        }
        onRejected: annotationField.text = ""
    }
}

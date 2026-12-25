pragma ComponentBehavior: Bound
import QtQuick
import Zalos

Item {
    id: root
    property url source: ""
    readonly property AnimatedImage anim: animLoader.item as AnimatedImage
    readonly property bool animReady: root.anim !== null && root.anim.status === Image.Ready
    readonly property int status: root.animReady ? Image.Ready : img.status
    property alias sourceSize: img.sourceSize
    property alias fillMode: img.fillMode
    readonly property real implicitImageWidth: (root.animReady && root.anim.implicitWidth > 0)
                                               ? root.anim.implicitWidth : img.implicitWidth
    readonly property real implicitImageHeight: (root.animReady && root.anim.implicitHeight > 0)
                                                ? root.anim.implicitHeight : img.implicitHeight
    property url animatedSource: ""
    property bool animate: true
    property real radius: 8
    property bool topOnly: false
    property int blur: 0
    property color tint: "transparent"
    property int tintContrast: 0
    property bool cache: true
    property bool errorGlyph: true
    property bool autoRetryRecent: false
    property int retryCount: 0
    property int autoRetryAttempt: 0
    property bool loadSlow: false
    property bool reloading: false
    property bool failedTransient: false
    readonly property int retryRevision: ZaloClient.imageRetryRevision

    readonly property bool gpu: GraphicsInfo.api !== GraphicsInfo.Software
    readonly property bool ready: (img.status === Image.Ready && TextUtils.urlText(img.source) !== "") || root.animReady
    readonly property real screenDpr: Screen.devicePixelRatio || 1
    readonly property bool needsMipmap: root.gpu && root.decodeEdge(root.width) >= 2 * root.width
    readonly property int roundedRadius: Math.max(0, Math.round(root.radius))
    readonly property bool cropMode: img.fillMode === Image.PreserveAspectCrop
    readonly property int roundedBoxW: Math.max(0, Math.ceil(root.width / 16) * 16)
    readonly property int roundedBoxH: (root.cropMode && root.width > 0)
                                       ? Math.max(0, Math.min(4096, Math.round(root.roundedBoxW * root.height / root.width)))
                                       : Math.max(0, Math.ceil(root.height / 16) * 16)
    readonly property string sourceText: TextUtils.urlText(root.source)
    readonly property string resolvedSource: (root.blur > 0 || root.tint.a > 0)
        ? MediaSource.toFrostedRoundedSource(root.source, root.roundedRadius, root.topOnly, root.cropMode,
                                             root.roundedBoxW, root.roundedBoxH, root.blur, root.tint, root.tintContrast)
        : MediaSource.toRoundedSource(root.source, root.roundedRadius, root.topOnly, root.cropMode,
                                      root.roundedBoxW, root.roundedBoxH)

    function decodeEdge(px: real): int {
        return Math.min(2048, Math.max(128, Math.ceil(px / 128) * 128));
    }

    function retry(): void {
        const raw = TextUtils.urlText(root.source);
        if (raw === "") return;
        ZaloClient.retryMedia(raw);
        autoRetryTimer.stop();
        root.autoRetryAttempt = 0;
        root.retryCount = root.retryCount + 1;
        root.reload();
    }

    function reload(): void {
        root.reloading = true;
        root.reloading = false;
    }

    onRetryRevisionChanged: {
        if (!root.failedTransient || img.status !== Image.Error) return;
        root.retry();
    }

    onSourceChanged: {
        root.failedTransient = false;
        autoRetryTimer.stop();
        root.autoRetryAttempt = 0;
        root.loadSlow = false;
        slowTimer.restart();
    }

    Timer {
        id: slowTimer
        interval: 120
        onTriggered: {
            if (!root.ready) root.loadSlow = true;
        }
    }

    Timer {
        id: autoRetryTimer
        repeat: false
        onTriggered: {
            if (!root.visible || !UiWindow.showing || img.status !== Image.Error) return;
            if (root.sourceText === "" || ZaloClient.isMediaTooLarge(root.sourceText)) return;
            ZaloClient.retryMedia(root.sourceText);
            root.autoRetryAttempt = root.autoRetryAttempt + 1;
            root.reload();
        }
    }

    Rectangle {
        anchors.fill: parent
        radius: root.radius
        color: Theme.mediaPlaceholder
        visible: !root.ready ? (root.loadSlow || img.status !== Image.Loading) : img.opacity < 1.0
        Loader {
            anchors.centerIn: parent
            width: Theme.dp(20)
            height: Theme.dp(20)
            active: img.status === Image.Loading && root.loadSlow
                    && !root.animReady && root.width >= 48 && root.height >= 48
                    && root.visible && UiWindow.showing
            source: active ? Qt.resolvedUrl("ZBusyIndicator.qml") : ""
        }
        ZIcon {
            objectName: "roundedImageErrorGlyph"
            anchors.centerIn: parent
            visible: root.errorGlyph && img.status === Image.Error && !autoRetryTimer.running
                     && !root.animReady && root.width >= 24 && root.height >= 24
            name: "image"
            size: Math.min(24, Math.round(Math.min(root.width, root.height) * 0.45))
            color: ThemeManager.secondaryTextColor
        }
    }
    Image {
        id: img
        anchors.fill: parent
        source: root.reloading ? "" : root.resolvedSource
        asynchronous: true
        cache: root.cache
        smooth: true
        mipmap: root.needsMipmap
        fillMode: Image.PreserveAspectCrop
        sourceSize.width: root.decodeEdge(root.width)
        sourceSize.height: root.decodeEdge(root.height)
        visible: !root.animReady
        opacity: img.status === Image.Ready ? 1.0 : 0.0
        Behavior on opacity {
            enabled: root.loadSlow
            NumberAnimation { duration: 150 }
        }
        onStatusChanged: {
            if (img.status === Image.Loading) {
                if (!root.loadSlow && !slowTimer.running) slowTimer.restart();
            } else if (img.status === Image.Ready) {
                slowTimer.stop();
                autoRetryTimer.stop();
                root.autoRetryAttempt = 0;
                root.failedTransient = false;
            } else if (status === Image.Error && !root.animReady) {
                root.failedTransient = ZaloClient.isImageFailureTransient(root.sourceText);
                if ((root.autoRetryRecent || root.failedTransient) && root.visible && UiWindow.showing
                        && root.autoRetryAttempt < 3 && root.sourceText !== "" && !ZaloClient.isMediaTooLarge(root.sourceText)) {
                    autoRetryTimer.interval = root.autoRetryAttempt === 0 ? 2000 : (root.autoRetryAttempt === 1 ? 5000 : 10000);
                    autoRetryTimer.restart();
                }
            }
        }
    }
    Loader {
        id: animLoader
        anchors.fill: parent
        active: root.animate && TextUtils.urlText(root.animatedSource) !== ""
        sourceComponent: AnimatedImage {
            source: root.animatedSource
            cache: false
            smooth: true
            fillMode: img.fillMode
            playing: root.animate && status === Image.Ready && root.visible && UiWindow.showing
            visible: status === Image.Ready
        }
    }
}

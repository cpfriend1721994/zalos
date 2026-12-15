pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Window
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
    property bool cache: true
    property bool errorGlyph: true
    property bool pooled: false
    property bool autoRetryRecent: false
    property int retryCount: 0
    property int autoRetryAttempt: 0

    function retry(): void {
        const src = root.source;
        const raw = TextUtils.urlText(src);
        if (raw === "") return;
        autoRetryTimer.stop();
        root.autoRetryAttempt = 0;
        ZaloClient.retryMedia(raw);
        img.source = "";
        root.retryCount = root.retryCount + 1;
        img.source = MediaSource.toSource(src);
    }

    onSourceChanged: {
        autoRetryTimer.stop();
        root.autoRetryAttempt = 0;
    }

    Timer {
        id: autoRetryTimer
        repeat: false
        onTriggered: {
            if (!root.visible || root.pooled || !UiWindow.showing || img.status !== Image.Error) return;
            const src = root.source;
            const raw = TextUtils.urlText(src);
            if (raw === "" || ZaloClient.isMediaTooLarge(raw)) return;
            root.autoRetryAttempt = root.autoRetryAttempt + 1;
            ZaloClient.retryMedia(raw);
            img.source = "";
            img.source = MediaSource.toSource(src);
        }
    }
    readonly property bool gpu: GraphicsInfo.api !== GraphicsInfo.Software
    readonly property bool ready: (img.status === Image.Ready && TextUtils.urlText(img.source) !== "") || root.animReady
    readonly property real screenDpr: Screen.devicePixelRatio || 1
    function decodeEdge(px: real): int {
        return Math.min(2048, Math.max(128, Math.ceil(px / 128) * 128));
    }
    readonly property size layerTextureSize: Qt.size(Math.min(4096, Math.max(1, Math.ceil(root.width * (root.screenDpr > 1 ? root.screenDpr : 1)))),
                                                     Math.min(4096, Math.max(1, Math.ceil(root.height * (root.screenDpr > 1 ? root.screenDpr : 1)))))
    property bool maskArmed: false
    readonly property bool masked: gpu && maskLoader.status === Loader.Ready

    onReadyChanged: if (ready) maskArmed = true
    onAnimReadyChanged: if (!animReady && (img.status === Image.Null || img.status === Image.Error)) maskArmed = false
    onWidthChanged: {
        if (masked && !contentLayer.live) contentLayer.scheduleUpdate();
        if (masked) maskLayer.scheduleUpdate();
    }
    onHeightChanged: {
        if (masked && !contentLayer.live) contentLayer.scheduleUpdate();
        if (masked) maskLayer.scheduleUpdate();
    }
    onRadiusChanged: if (masked) maskLayer.scheduleUpdate()
    onTopOnlyChanged: if (masked) maskLayer.scheduleUpdate()
    onScreenDprChanged: {
        if (masked && !contentLayer.live) contentLayer.scheduleUpdate();
        if (masked) maskLayer.scheduleUpdate();
    }
    onMaskedChanged: {
        if (masked && !contentLayer.live) contentLayer.scheduleUpdate();
        if (masked) maskLayer.scheduleUpdate();
    }

    Rectangle {
        anchors.fill: parent
        radius: root.radius
        color: Theme.mediaPlaceholder
        visible: !root.ready
        Loader {
            anchors.centerIn: parent
            width: Theme.dp(20)
            height: Theme.dp(20)
            active: img.status === Image.Loading
                    && !root.animReady && root.width >= 48 && root.height >= 48
                    && root.visible && UiWindow.showing && !root.pooled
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
    Item {
        id: content
        anchors.fill: parent
        Image {
            id: img
            anchors.fill: parent
            source: MediaSource.toSource(root.source)
            asynchronous: true
            cache: root.cache
            smooth: true
            mipmap: true
            fillMode: Image.PreserveAspectCrop
            sourceSize.width: root.decodeEdge(root.width)
            sourceSize.height: root.decodeEdge(root.height)
            visible: !root.animReady
            onStatusChanged: {
                if (status === Image.Ready) {
                    autoRetryTimer.stop();
                    root.autoRetryAttempt = 0;
                    if (root.masked) {
                        if (!contentLayer.live) contentLayer.scheduleUpdate();
                        maskLayer.scheduleUpdate();
                    }
                } else if (status === Image.Error && !root.animReady) {
                    root.maskArmed = false;
                    const raw = TextUtils.urlText(root.source);
                    if (root.autoRetryRecent && root.visible && !root.pooled && UiWindow.showing
                            && root.autoRetryAttempt < 3 && raw !== "" && !ZaloClient.isMediaTooLarge(raw)) {
                        autoRetryTimer.interval = root.autoRetryAttempt === 0 ? 2000 : (root.autoRetryAttempt === 1 ? 5000 : 10000);
                        autoRetryTimer.restart();
                    }
                } else if (status === Image.Null && !root.animReady) {
                    root.maskArmed = false;
                }
            }
            onSourceChanged: if (root.masked && !contentLayer.live) contentLayer.scheduleUpdate()
        }
        Loader {
            id: animLoader
            anchors.fill: parent
            active: TextUtils.urlText(root.animatedSource) !== ""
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
    ShaderEffectSource {
        id: contentLayer
        anchors.fill: content
        sourceItem: root.masked ? content : null
        hideSource: root.masked
        textureSize: root.layerTextureSize
        live: root.animReady && root.animate && root.visible && UiWindow.showing
        visible: false
    }
    Item {
        id: maskShape
        anchors.fill: parent
        visible: root.masked
        Rectangle {
            id: maskRect
            anchors.fill: parent
            radius: root.radius
            Rectangle {
                visible: root.topOnly
                anchors.bottom: maskRect.bottom
                width: maskRect.width
                height: root.radius
            }
        }
    }
    ShaderEffectSource {
        id: maskLayer
        anchors.fill: maskShape
        sourceItem: root.masked ? maskShape : null
        hideSource: root.masked
        textureSize: root.layerTextureSize
        live: false
        visible: false
    }
    Loader {
        id: maskLoader
        anchors.fill: content
        active: ZaloClient.effectsAvailable && root.gpu && root.radius > 0 && root.visible && !root.pooled && (root.ready || root.maskArmed)
        visible: root.ready
        source: "ZMaskEffect.qml"
        onLoaded: {
            const effect = maskLoader.item as ZMaskEffect;
            effect.source = contentLayer;
            effect.maskSource = maskLayer;
            if (!contentLayer.live) contentLayer.scheduleUpdate();
            maskLayer.scheduleUpdate();
        }
    }
}
